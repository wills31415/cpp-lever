---
name: CI anomaly
about: A defect of the CI or of the circuit themselves, found by reading (the detector opens the others)
title: "CI anomaly: "
labels: ci-anomaly
---

<!-- A wrong verdict, a hang or a timeout, a missing, duplicated or lost run, a merge blocked or let
through wrongly, a gap a check should have covered. A run of a pull request that fails because the
code is wrong is the CI doing its job: not an anomaly; a background run that fails on main always
is one (main receives only green pull requests). The label is the one of `anomalies.label` in ci/circuit.yml.
Only issues opened by a person with write access count for the release gate. Closing means
explained: an empty Cause or Action reopens the issue. -->

## Symptom

<!-- Where (pull request, run link, job), what was seen, with figures. -->

## Cause

<!-- Why it happened (may wait until it is known). -->

## Action

<!-- What was changed (pull request, setting) and how it is confirmed. -->
