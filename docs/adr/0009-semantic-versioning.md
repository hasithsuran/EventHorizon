# ADR 0009: Semantic versioning with one project-wide version

- **Status:** Accepted
- **Date:** 2026-12-01

## Context

EventHorizon is a single repository holding several apps (SimFy, compositor,
master-control-module) that are built and run together. Each app declared its
own `project(<name> VERSION 1.0.0)`, and the root declared a separate 1.0.0.
Nothing has been released yet, and the interfaces other people will build on
(the CAN register protocol, and later the Python rover API for students) are
still changing.

Two problems followed: the versions claimed a stable 1.0 that does not exist,
and four independent numbers would drift apart even though the apps ship as one
unit.

## Decision

- Follow [Semantic Versioning 2.0.0](https://semver.org/spec/v2.0.0.html),
  `MAJOR.MINOR.PATCH`.
- Stay on **0.y.z during initial development**, starting at **0.1.0**. In 0.x:
  - bump MINOR for new features *and* breaking changes,
  - bump PATCH for fixes only.
- **One version for the whole project**, set only on the root
  `project(EventHorizon VERSION x.y.z)`. App-level `project()` calls declare no
  version; anything that needs it (compile definitions, component Doxyfiles)
  reads `CMAKE_PROJECT_VERSION`.
- A release is a git tag `vX.Y.Z` on the commit that sets that version, with the
  `[Unreleased]` section of [CHANGELOG.md](../../CHANGELOG.md) moved under
  `[X.Y.Z] - <date>`. Pre-release labels (`-alpha.1`, `-rc.1`) may be used in
  tags and the changelog only, because CMake's `project(VERSION)` accepts
  numbers only.
- **1.0.0** is declared when the public interfaces (CAN register protocol,
  Python rover API) are documented and considered stable. From then on a
  breaking change to them requires a MAJOR bump.

## Consequences

- `--version`, the master-control-module footer and the generated docs all show
  the same number, changed in one place.
- Version numbers say nothing about which app changed; the changelog does.
- Apps cannot be released independently. If that is ever needed (for example a
  separately distributed Python package), it gets its own version and a new ADR.

## Alternatives considered

- **Per-app versions.** Matches the per-app `project()` calls, but the apps are
  never shipped separately, so it adds bookkeeping without information.
- **Start at 0.0.1.** Allowed by SemVer, but the spec recommends 0.1.0 as the
  first development release, and patch numbers are better kept for fixes.
- **Calendar versioning (e.g. 2026.12).** Simple for release trains, but gives
  no signal about breaking changes, which matters once students write code
  against the rover API.
