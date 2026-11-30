# ADR 0001: Record architecture decisions

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

Component architecture documents (`apps/*/docs/architecture.md`) describe how
the system works *now*. They do not keep the reasons behind a design or the
alternatives that were rejected, so that knowledge is lost when the documents
are updated.

## Decision

Record each significant design decision as an Architecture Decision Record in
`docs/adr/`, numbered sequentially (`NNNN-short-title.md`), using these
sections:

- **Status:** Proposed, Accepted, Deprecated, or Superseded by ADR NNNN
- **Context:** the forces and constraints at the time
- **Decision:** what was decided
- **Consequences:** what becomes easier or harder, including measured costs
- **Alternatives considered:** options rejected and why (optional)

Accepted records are not rewritten; a changed decision gets a new record that
supersedes the old one. User-visible effects are also listed in
`CHANGELOG.md`.

## Consequences

- Reasons for the current design can be looked up instead of rediscovered.
- Architecture documents stay focused on the current state and link to ADRs
  for background.
- Writing a record is a small extra step for each significant change.
