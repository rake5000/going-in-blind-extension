# Regression requirements - Going In Blind Extension

Baseline: GitHub 0.9.2 (DK2 112), commit 0d6ea9d6a0bb3c044d582d978a88de6405035446. User reports a newer working DK2 113 installation; local source must be recovered before behavioral equivalence is asserted.

## Required behavior
- Hide field-of-view and grenade path/area previews on concealed interiors; reveal normally when appropriate.
- Preserve official roof mask, floor-plus-roof coverage, wall supplement, direct roof/surface masks and fast fog-only path.
- Preserve live GPU coverage masking, no CPU image readback in normal operation, and existing render state restoration and fallback behavior.
- Preserve extension enable setting identity, disabled rendering, base mod compatibility and Workshop metadata.
- Preserve normal, MSAA and sRGB framebuffer behavior.
- Verify mission restart, transitions, tactical pause, execution and coexistence with other mods; compare runtime performance against the last working build.

## Gates
- Recover and reconcile the latest local source; verify shader inputs and hashes for exact game version and base mod.
- Verify native symbols, member offsets, virtual calls, hook register/return contracts, shader pairing and render ordering on 114.
- Run all existing tests (test_release, test_patch, test_live, test_live --msaa, test_live --srgb), with warnings as errors; extend for changed contracts.
- Require exact DLL SHA-256, source commit, offline symtest success and extension-specific ready marker; no artifact eligible for installation without all required gates or explicitly documented local graphics validation.

Status: requirements are provisional until the local 113 baseline is recovered. No compatibility or test pass is claimed.
