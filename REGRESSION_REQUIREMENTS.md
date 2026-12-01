# Regression requirements - Going In Blind Extension

Baseline: recovered local 0.9.4-dev (DK2 112/113), source commit 9c82f02216b59c8b969e9e9b246698b13adc39ac. All 23 collected source files match the Git tree after normalizing CRLF to LF. All 38 collected file SHA-256 values match the collection manifest. Installed extension title: Going In Blind Rake5000 Extension.

## Required behavior
- Hide field-of-view and grenade path/area previews on concealed interiors; reveal normally when appropriate.
- Preserve official roof mask, floor-plus-roof coverage, wall supplement, direct roof/surface masks and fast fog-only path.
- Preserve live GPU coverage masking, no CPU image readback in normal operation, and existing render state restoration and fallback behavior.
- Preserve extension enable setting identity, disabled rendering, base mod compatibility and Workshop metadata.
- Preserve normal, MSAA and sRGB framebuffer behavior.
- Verify mission restart, transitions, tactical pause, execution and coexistence with other mods; compare runtime performance against the last working build.

## Gates
- Recovered local source verified against Git blobs; verify collected shader inputs and game hash on validation runner.
- Verify native symbols, member offsets, virtual calls, hook register/return contracts, shader pairing and render ordering on 114.
- Run all existing tests (test_release, test_patch, test_live, test_live --msaa, test_live --srgb), with warnings as errors; extend for changed contracts.
- Require exact DLL SHA-256, source commit, offline symtest success and extension-specific ready marker; no artifact eligible for installation without all required gates or explicitly documented local graphics validation.

## Recovered 1.13-specific contracts
- RenderPaths and ActualDrawCall are inlined; use RenderSceneUI scope and the DrawVertexArray/DrawClientSideBuffer wrappers.
- The throw trajectory is selected by both the native caller return address and the bound grenade texture, not texture identity alone. Do not mask the sound circle or unrelated draws.
- Preserve the exact 1.13 shader pair verification and failure-before-hooks regression tests.
- Keep the 112/113 initialization tests distinct from the 114 contract.

Status: exact local source recovered; no 114 compatibility or test pass claimed.
