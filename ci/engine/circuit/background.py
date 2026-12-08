"""Background runs (charter §7.4): the whole CI on the base branch, when nobody is waiting for it.

    background.py start   [--dry-run]   dispatch the CI workflow on the base if the repository is
                                        idle (no run of it for `idle_hours`) and no background run
                                        started within `every_hours`;
    background.py cancel                cancel the background runs in progress (a PR starts);
    background.py report  --run ID      a finished background run that failed opens an issue
                                        (one per run), never blocking anything.

A background run is a run of the CI workflow on the base branch started by workflow_dispatch;
with no pull request, the CI considers every path (all tests). It is dispatched as the circuit's
writer: the end of a run the workflow token started starts no workflow, so neither `report` nor the
anomaly detector would ever see it.
"""

import argparse
from datetime import datetime, timedelta, timezone

import yaml

from common import Log, ensure_label, gh, gh_api, gh_write, load_config, repository, root


def settings() -> dict:
    return yaml.safe_load((root() / "ci/circuit.yml").read_text())["background"]


def runs(repo: str, workflow: str, **query) -> list[dict]:
    params = "&".join(f"{k}={v}" for k, v in {"per_page": 50, **query}.items())
    return gh_api(f"repos/{repo}/actions/workflows/{workflow}/runs?{params}")["workflow_runs"]


def created(run: dict) -> datetime:
    return datetime.fromisoformat(run["created_at"].replace("Z", "+00:00"))


def background_runs(cfg, repo: str, **query) -> list[dict]:
    return runs(repo, cfg.ci_workflow, branch=cfg.base, event="workflow_dispatch", **query)


def start(cfg, repo: str, log: Log, dry: bool) -> None:
    s, now = settings(), datetime.now(timezone.utc)
    latest = runs(repo, cfg.ci_workflow, per_page=1)
    if latest and now - created(latest[0]) < timedelta(hours=s["idle_hours"]):
        log(f"not idle: last CI run {latest[0]['html_url']} at {latest[0]['created_at']}")
        return
    previous = background_runs(cfg, repo, per_page=1)
    if previous and now - created(previous[0]) < timedelta(hours=s["every_hours"]):
        log(f"a background run already started at {previous[0]['created_at']}")
        return
    if dry:
        log(f"would dispatch `{cfg.ci_workflow}` on `{cfg.base}`")
        return
    gh_write("workflow", "run", cfg.ci_workflow, "--repo", repo, "--ref", cfg.base)
    log(f"background run dispatched: `{cfg.ci_workflow}` on `{cfg.base}`")


def cancel(cfg, repo: str, log: Log) -> None:
    active = [r for status in ("queued", "in_progress")
              for r in background_runs(cfg, repo, status=status)]
    for run in active:
        gh("run", "cancel", str(run["id"]), "--repo", repo)
        log(f"background run {run['html_url']} cancelled: a pull request starts")
    if not active:
        log("no background run in progress")


def report(cfg, repo: str, log: Log, run_id: str) -> None:
    run = gh_api(f"repos/{repo}/actions/runs/{run_id}")
    if not (run["event"] == "workflow_dispatch" and run["head_branch"] == cfg.base):
        log(f"run {run_id} is not a background run")
        return
    if run["conclusion"] in ("success", "cancelled", "skipped"):
        log(f"background run {run['html_url']}: {run['conclusion']}")
        return
    label = settings()["issue_label"]
    title = f"Background run failed: {run['head_sha'][:12]}"
    existing = gh("issue", "list", "--repo", repo, "--label", label, "--state", "all",
                  "--search", f"\"{title}\" in:title", "--json", "number", "-q", ".[].number")
    if existing:
        log(f"issue #{existing.split()[0]} already reports this commit")
        return
    ensure_label(repo, label, "Failure of a background run (never blocking)", "d93f0b")
    body = (f"The background run {run['html_url']} ({run['conclusion']}) of `{cfg.base}` at "
            f"{run['head_sha']} failed. Background runs never block a pull request; this issue tracks "
            "the failure until it is understood.")
    url = gh("issue", "create", "--repo", repo, "--title", title, "--body", body, "--label", label)
    log(f"issue opened: {url}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("action", choices=["start", "cancel", "report"])
    ap.add_argument("--run")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    cfg, repo, log = load_config(args.config), repository(), Log(f"Background ({args.action})")
    if args.action == "start":
        start(cfg, repo, log, args.dry_run)
    elif args.action == "cancel":
        cancel(cfg, repo, log)
    else:
        report(cfg, repo, log, args.run)


if __name__ == "__main__":
    main()
