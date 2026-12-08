#!/usr/bin/env python3
"""Job inventory: a deterministic function of the Project file and the declared tables.

Inputs (all under --root): the Project file `project.yml`, the adapter tables
`ci/adapters/<adapter>/adapter.yml`, the platform facts `ci/platform.yml`.
Outputs: a human or Markdown view with the demand estimate (`show`), the reference inventory
`ci/inventory.txt` (`write`, `check`) and the job matrices for the workflow (`matrix`).

The timeouts are content, not inventory: `matrix --timeouts FILE` adds to each job the timeout
computed on the history by `timeouts.py`; without it, each job gets the declared default.
"""

from __future__ import annotations

import argparse
import difflib
import json
import os
import sys
from dataclasses import dataclass
from pathlib import Path

import yaml

import timeouts as timeouts_rule

IMAGE = "image"            # version shipped by the provider image
WHEN = ("always", "latest", "oldest")
SUMMARY = {"id": "summary", "name": "Summary"}
REFERENCE = "ci/inventory.txt"


class InventoryError(Exception):
    """A configuration error, naming the file and the key."""


@dataclass
class Model:
    project: dict
    tables: dict               # table name -> {key: properties}
    table_files: dict          # table name -> relative path
    jobs: dict                 # unique jobs
    jobs_file: str
    runners: list
    pools: dict
    root: Path | None = None   # where the scripts of the unique jobs are looked up


@dataclass
class Inventory:
    configs: list              # configuration jobs, in Project order
    unique: dict               # unique job id -> job
    pools: dict

    @property
    def total(self) -> int:
        return len(self.configs) + len(self.unique) + 1


def _load(root: Path, rel: str) -> dict:
    path = root / rel
    if not path.is_file():
        raise InventoryError(f"{rel}: file not found")
    data = yaml.safe_load(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise InventoryError(f"{rel}: expected a mapping at top level")
    return data


def _need(mapping, key, where: str):
    if not isinstance(mapping, dict) or key not in mapping:
        raise InventoryError(f"{where}: missing key '{key}'")
    return mapping[key]


def load(root: Path) -> Model:
    project = _load(root, "project.yml")
    adapter_dir = f"ci/adapters/{_need(project, 'adapter', 'project.yml')}"
    adapter = _load(root, f"{adapter_dir}/adapter.yml")
    tables, table_files = {}, {}
    for name, file in _need(adapter, "tables", f"{adapter_dir}/adapter.yml").items():
        table_files[name] = f"{adapter_dir}/{file}"
        tables[name] = _load(root, table_files[name])
    jobs_file = f"{adapter_dir}/{_need(adapter, 'jobs', f'{adapter_dir}/adapter.yml')}"
    platform = _load(root, "ci/platform.yml")
    return Model(project, tables, table_files, _load(root, jobs_file), jobs_file,
                 _need(platform, "runners", "ci/platform.yml"),
                 _need(platform, "pools", "ci/platform.yml"), root)


def _no_duplicates(names, where: str) -> None:
    seen = set()
    for name in names:
        if name in seen:
            raise InventoryError(f"{where}: duplicate '{name}'")
        seen.add(name)


def _lookup(model: Model, config: dict, ref: str, where: str) -> bool:
    """Evaluate `<table>.<property>` for a configuration."""
    table, _, prop = str(ref).partition(".")
    if table not in model.tables:
        raise InventoryError(f"{where}: unknown table '{table}' (declared: {sorted(model.tables)})")
    if not prop:
        raise InventoryError(f"{where}: expected '<table>.<property>', got '{ref}'")
    if table not in config:
        raise InventoryError(f"{where}: table '{table}' is not keyed by a configuration attribute")
    entry = model.tables[table].get(config[table])
    file = model.table_files[table]
    if not isinstance(entry, dict) or prop not in entry:
        raise InventoryError(f"{file}: {config[table]}: unknown property '{prop}' (used in {where})")
    if not isinstance(entry[prop], bool):
        raise InventoryError(f"{file}: {config[table]}.{prop}: expected true or false")
    return entry[prop]


def _applies(model: Model, variant: dict, config: dict, where: str) -> bool:
    when = _need(variant, "when", where)
    if when not in WHEN:
        raise InventoryError(f"{where}: unknown 'when: {when}' (expected one of {list(WHEN)})")
    if (when == "latest" and not config["latest"]) or (when == "oldest" and not config["oldest"]):
        return False
    if "if" in variant and not _lookup(model, config, variant["if"], f"{where}.if"):
        return False
    if "unless" in variant and _lookup(model, config, variant["unless"], f"{where}.unless"):
        return False
    return True


def _runner(model: Model, os_: str, arch: str, where: str) -> dict:
    for runner in model.runners:
        if runner.get("os") == os_ and runner.get("arch") == arch:
            pool = _need(runner, "pool", f"ci/platform.yml: runners.{os_}/{arch}")
            if pool not in model.pools:
                raise InventoryError(f"ci/platform.yml: runners.{os_}/{arch}: unknown pool '{pool}'")
            return runner
    raise InventoryError(f"ci/platform.yml: runners: no runner for os '{os_}', arch '{arch}' "
                         f"(needed by {where})")


def configurations(model: Model) -> list:
    """Every (platform, toolchain, version) in Project order, without variant."""
    toolchains = model.tables.get("toolchain")
    if toolchains is None:
        raise InventoryError("adapter.yml: tables: missing table 'toolchain'")
    platforms = _need(model.project, "platforms", "project.yml")
    _no_duplicates([p.get("name") for p in platforms], "project.yml: platforms")
    result = []
    for p in platforms:
        pname = _need(p, "name", "project.yml: platforms")
        where = f"project.yml: platforms.{pname}"
        tcs = _need(p, "toolchains", where)
        _no_duplicates([t.get("name") for t in tcs], f"{where}.toolchains")
        for t in tcs:
            tname = _need(t, "name", f"{where}.toolchains")
            twhere = f"{where}.toolchains.{tname}"
            if tname not in toolchains:
                raise InventoryError(f"{twhere}: unknown toolchain '{tname}' "
                                     f"(not in {model.table_files['toolchain']})")
            decl = toolchains[tname]
            versions = [str(v) for v in _need(t, "versions", twhere)]
            if not versions:
                raise InventoryError(f"{twhere}: empty 'versions'")
            _no_duplicates(versions, f"{twhere}.versions")
            runner = _runner(model, _need(p, "os", where), _need(p, "arch", where), where)
            for v in versions:
                image = decl.get("containers", {}).get(v, "") if runner.get("containers") else ""
                result.append({
                    "id": f"{tname}-{v}-{pname}",
                    "platform": pname, "os": p["os"], "arch": p["arch"],
                    "toolchain": tname,
                    "toolchain_display": _need(decl, "display", f"{model.table_files['toolchain']}: {tname}"),
                    "version": v, "oldest": v == versions[0], "latest": v == versions[-1],
                    "runner": _need(runner, "label", f"ci/platform.yml: runners.{p['os']}/{p['arch']}"),
                    "pool": runner["pool"], "container": image,
                    "capabilities": list(decl.get("capabilities", [])),
                })
    # Every value of a configuration attribute that keys a table must be in that table.
    for table, entries in model.tables.items():
        for c in result:
            if table in c and c[table] not in entries:
                raise InventoryError(f"{model.table_files[table]}: no entry for '{c[table]}' "
                                     f"(needed by project.yml: platforms.{c['platform']})")
    return result


def _label(display: str, c: dict) -> str:
    tc = c["toolchain_display"] if c["version"] == IMAGE else f"{c['toolchain_display']} {c['version']}"
    return f"{display} · {tc} · {c['platform']}"


def _public(c: dict) -> dict:
    # Capabilities stay in the job: workflow steps may depend on a declared capability.
    return dict(c)


def compute(model: Model) -> Inventory:
    configs = configurations(model)
    variants = _need(model.project, "variants", "project.yml")
    _no_duplicates([v.get("name") for v in variants], "project.yml: variants")
    jobs = []
    for c in configs:
        for v in variants:
            vname = _need(v, "name", "project.yml: variants")
            where = f"project.yml: variants.{vname}"
            if _applies(model, v, c, where):
                display = _need(v, "display", where)
                job = _public(c)
                job.update(id=f"{vname}-{c['id']}", name=_label(display, c),
                           variant=vname, variant_display=display)
                jobs.append(job)
    unique = {}
    for jid, spec in model.jobs.items():
        where = f"{model.jobs_file}: {jid}"
        if jid == SUMMARY["id"]:
            raise InventoryError(f"{where}: '{jid}' is reserved for the engine")
        requires = set(_need(spec, "requires", where))
        host = next((c for c in configs if requires <= set(c["capabilities"])), None)
        if host is None:
            raise InventoryError(f"{where}: no configuration has capabilities {sorted(requires)}")
        run = _need(spec, "run", where)
        if model.root is not None and not (model.root / run).is_file():
            raise InventoryError(f"{where}: run: {run}: file not found")
        job = {"name": _need(spec, "display", where), **_public(host), "id": jid, "run": run,
               "host": bool(spec.get("host", False)), "selective": bool(spec.get("selective", False))}
        if job["host"]:
            job["container"] = ""   # on the runner itself: no container, no toolchain
        unique[jid] = job
    for name, pool in model.pools.items():
        parent = pool.get("parent")
        if parent is not None and parent not in model.pools:
            raise InventoryError(f"ci/platform.yml: pools.{name}: unknown parent '{parent}'")
        _need(pool, "capacity", f"ci/platform.yml: pools.{name}")
    _no_duplicates([j["id"] for j in jobs] + list(unique) + [SUMMARY["id"]], "inventory: job ids")
    return Inventory(jobs, unique, model.pools)


# --- Outputs -------------------------------------------------------------------------------------

def _unique_label(j: dict) -> str:
    return _label(j["name"], j)


def reference_text(inv: Inventory) -> str:
    def where(j):
        return f"  [{j['runner']}" + (f", container {j['container']}]" if j["container"] else "]")
    lines = [
        "# Reference job inventory. Generated: do not edit.",
        "# Regenerate with: uv run --no-project --with-requirements ci/engine/requirements.txt \\",
        "#   python ci/engine/inventory.py write",
        "# A test recomputes it from the Project file on each pull request and fails on any",
        "# difference, so a change to the promise shows the added or removed jobs in this diff.",
        f"# Total: {inv.total} jobs",
        "",
        f"## Configuration jobs ({len(inv.configs)})",
        *(j["name"] + where(j) for j in inv.configs),
        "",
        f"## Unique jobs ({len(inv.unique)})",
        *(_unique_label(j) + where(j) for j in inv.unique.values()),
        "",
        "## Engine jobs (1)",
        SUMMARY["name"],
    ]
    return "\n".join(lines) + "\n"


def _ancestors(pools: dict, name: str) -> list:
    chain = []
    while name is not None and name not in chain:
        chain.append(name)
        name = pools[name].get("parent")
    return chain


def demand(inv: Inventory) -> tuple[list, dict]:
    """Phases (plan, wave, summary) and the peak demand per pool.

    The plan and Summary jobs are counted against the root pools (pools without a parent)."""
    roots = [n for n, p in inv.pools.items() if p.get("parent") is None]
    wave = inv.configs + list(inv.unique.values())
    phases = [("plan", 1, {r: 1 for r in roots}), ("wave", len(wave), {}),
              (SUMMARY["name"], 1, {r: 1 for r in roots})]
    for j in wave:
        for pool in _ancestors(inv.pools, j["pool"]):
            phases[1][2][pool] = phases[1][2].get(pool, 0) + 1
    peak = {n: max(ph[2].get(n, 0) for ph in phases) for n in inv.pools}
    return phases, peak


def _short(image: str) -> str:
    name, _, digest = image.partition("@sha256:")
    return f"{name}@{digest[:12]}" if digest else image


def show_text(inv: Inventory, markdown: bool) -> str:
    phases, peak = demand(inv)
    rows = ([(j["name"], j["runner"], _short(j["container"])) for j in inv.configs],
            [(_unique_label(j), j["runner"], _short(j["container"])) for j in inv.unique.values()],
            [(SUMMARY["name"], "", "")])
    titles = ("Configuration jobs", "Unique jobs", "Engine jobs")
    order = " -> ".join(f"{name} ({n})" for name, n, _ in phases)
    out = []
    warnings = []
    for name in sorted(inv.pools):
        cap = inv.pools[name]["capacity"]
        if peak[name] > cap:
            warnings.append(f"WARNING: pool '{name}': peak demand {peak[name]} exceeds capacity "
                            f"{cap}; {peak[name] - cap} jobs wait")
    if markdown:
        out += [f"### Job inventory: {inv.total} jobs", ""]
        for title, rs in zip(titles, rows):
            out += [f"**{title} ({len(rs)})**", "", "| Job | Runner | Container |", "|---|---|---|",
                    *(f"| {a} | {b} | {f'`{c}`' if c else ''} |" for a, b, c in rs), ""]
        out += [f"**Order:** {order}", "", "| Pool | Peak demand | Capacity |", "|---|---:|---:|",
                *(f"| {n} | {peak[n]} | {inv.pools[n]['capacity']} |" for n in sorted(inv.pools)), ""]
        out += [f"> **{w}**" for w in warnings]
    else:
        out += [f"Job inventory: {inv.total} jobs", ""]
        width = max(len(a) for rs in rows for a, _, _ in rs)
        for title, rs in zip(titles, rows):
            out += [f"{title} ({len(rs)})",
                    *(f"  {a:<{width}}  {b:<18}  {c}".rstrip() for a, b, c in rs), ""]
        out += [f"Order: {order}", "Peak demand per pool:",
                *(f"  {n:<10} {peak[n]:>3} / {inv.pools[n]['capacity']}" for n in sorted(inv.pools))]
        out += warnings
    return "\n".join(out).rstrip("\n") + "\n"


def load_timeouts(path: Path) -> dict:
    """A timeouts file of `timeouts.py`: `{"default": minutes, "jobs": {name: minutes}}`."""
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        raise InventoryError(f"{path}: cannot read the timeouts: {e}") from e
    def minutes(value) -> bool:
        return isinstance(value, int) and not isinstance(value, bool) and value > 0
    if not isinstance(data, dict) or not minutes(data.get("default")):
        raise InventoryError(f"{path}: 'default': expected a positive integer")
    jobs = data.get("jobs", {})
    if not isinstance(jobs, dict) or not all(minutes(v) for v in jobs.values()):
        raise InventoryError(f"{path}: 'jobs': expected job name -> positive integer")
    return {"default": data["default"], "jobs": jobs}


def matrix(inv: Inventory, timeouts: dict) -> dict:
    """The job matrices, each job with its `timeout` in minutes (by job name, else the default)."""
    def timed(job: dict) -> dict:
        return {**job, "timeout": timeouts["jobs"].get(job["name"], timeouts["default"])}
    return {"config": {"include": [timed(j) for j in inv.configs]},
            "unique": {"include": [timed(j) for j in inv.unique.values()]}}


def check(inv: Inventory, root: Path) -> tuple[bool, str]:
    path = root / REFERENCE
    if not path.is_file():
        return False, f"{REFERENCE}: file not found; run 'inventory.py write'\n"
    expected, actual = path.read_text(encoding="utf-8"), reference_text(inv)
    if expected == actual:
        return True, f"{REFERENCE}: up to date ({inv.total} jobs)\n"
    diff = difflib.unified_diff(expected.splitlines(True), actual.splitlines(True),
                                f"{REFERENCE} (reference)", "computed from project.yml")
    return False, "".join(diff) + f"{REFERENCE}: out of date; run 'inventory.py write' and review the diff\n"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2],
                        help="repository root (default: deduced from this script)")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("show", help="print the inventory and the demand estimate").add_argument(
        "--markdown", action="store_true", help="Markdown, for a step summary")
    sub.add_parser("write", help=f"write the reference inventory {REFERENCE}")
    sub.add_parser("check", help=f"compare with {REFERENCE}; exit 1 on difference")
    sub.add_parser("matrix", help="print the job matrices as JSON (and write $GITHUB_OUTPUT)").add_argument(
        "--timeouts", type=Path, help="timeouts file of timeouts.py (default: the declared default for every job)")
    args = parser.parse_args(argv)
    try:
        inv = compute(load(args.root))
        if args.command == "matrix":
            if args.timeouts:
                timeouts = load_timeouts(args.timeouts)
            else:
                timeouts = {"default": timeouts_rule.load_rule(args.root).default, "jobs": {}}
    except (InventoryError, timeouts_rule.TimeoutsError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    if args.command == "show":
        sys.stdout.write(show_text(inv, args.markdown))
    elif args.command == "write":
        (args.root / REFERENCE).write_text(reference_text(inv), encoding="utf-8")
        print(f"{REFERENCE}: written ({inv.total} jobs)")
    elif args.command == "check":
        ok, message = check(inv, args.root)
        (sys.stdout if ok else sys.stderr).write(message)
        return 0 if ok else 1
    else:
        m = matrix(inv, timeouts)
        print(json.dumps(m, indent=2, ensure_ascii=False))
        if out := os.environ.get("GITHUB_OUTPUT"):
            with open(out, "a", encoding="utf-8") as f:
                for key in ("config", "unique"):
                    f.write(f"{key}={json.dumps(m[key], ensure_ascii=False, separators=(',', ':'))}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
