"""Enable auto-merge (merge commit) on a pull request, unless it is a draft or merged by hand
(the release one, those of the platform watch).

Usage: automerge.py --pr N [--config ci/circuit.yml]
"""

import argparse

from common import Log, gh, gh_json, labels, load_config, repository


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pr", type=int, required=True)
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    cfg, repo, log = load_config(args.config), repository(), Log("Auto-merge")
    pr = gh_json("pr", "view", str(args.pr), "--repo", repo, "--json", "isDraft,labels,autoMergeRequest,state")
    if pr["state"] != "OPEN" or pr["isDraft"]:
        log(f"#{args.pr}: {'draft' if pr['isDraft'] else pr['state'].lower()}, auto-merge not enabled")
    elif held := sorted(labels(pr) & cfg.by_hand):
        log(f"#{args.pr}: labelled `{held[0]}`, merged by hand")
    elif pr["autoMergeRequest"]:
        log(f"#{args.pr}: auto-merge already enabled")
    else:
        gh("pr", "merge", str(args.pr), "--repo", repo, "--auto", "--merge")
        log(f"#{args.pr}: auto-merge enabled (merge commit once the required checks pass)")


if __name__ == "__main__":
    main()
