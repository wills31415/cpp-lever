Each anomaly of the CI itself (timeout, unstable verdict, re-run, duplicate run, green pull request
blocked) becomes an issue when it happens, with a daily sweep as a backup; a new occurrence on the
same job comments the open issue; closing one means it is explained; the release pull request waits
until every such issue is closed, and the release archives them in `design/ci-incidents.md`. Pull
requests no longer fail on the history of the CI.
