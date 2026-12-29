# 10. Collect changes in `next`, release when asked

- Status: accepted
- Date: 2026-12-29

## Context

Four versions were published within a few days, some hours apart. Users are asked to update each time.

## Decision

Work is merged into the branch `next`, which has an open pull request to `main`. A version is published when the
maintainer decides it.

## Consequences

Fewer and better tested versions, with one place to review what is coming. A fix may wait a few days for its
release.
