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

## 1.14 native contract
- Audited exact 114 executable SHA-256 `4b453c079e52102fd4598de86855b374d290059bd30b82a8e7f73168df518e40` against recovered 113.
- Texture offset 0x924, shader field 0x908, trajectory call RVA 0x159866, return RVA 0x15986b; exact argument bytes and target verified. Both draw wrappers retain the 113 calling contracts.
- Native shader pair path.vert/downscaleUI.frag verified; shader setup occurs outside the path loop. Normalized roof, shader text, solid-scene, batch and vertex-array instruction streams match 113. Other audited differences are relocated data/member offsets, not changed render flow.
- OpenGL regression now checks return-address AND texture discrimination, including wrong caller with correct texture.
- Native audit passed: https://github.com/rake5000/dk2-symbol-checks/actions/runs/46867838920 . Compilation, real OpenGL tests and loader initialization still require validation.


## Steam build 27084057 (2026-12-02)
- Exact EXE/PDB hashes: 9847f612b2ccd97f98a0d8dcddfdbae53e23bc24ad6531db8c5e56b8b0a93b90 / 43a2b965f8852c77de8f6f5ec9b77f266b67c766eca6397088ab9ed2bc4d5cfd. PE timestamp 0x6b0fe9fc, image 0x14a5000, CodeView GUID 89e376e1-be6c-42a1-8b2c-e94e867605b2 age 1. PDB identity independently matched the PE. Nine game shader hashes unchanged.
- Restored RenderPaths and ActualDrawCall; RenderSceneUI calls RenderPaths and the exact trajectory site in RenderPaths calls DrawVertexArray, which calls ActualDrawCall. Retain the lower-level draw interception for all render submissions, with a TLS caller guard across the vertex-array wrapper for grenade trajectory alone.
- PDB: grenade texture 0x924, Texture.id 0, shader inModelMatrix 0x10. Native shader pair path.vert/downscaleUI.frag stored at 0x908. TextureManagerImpl vtable slot 0x28 Get and slot 0x88 Bind checked. Roof and shader-text entry arguments verified.
- Exact new-build caller, texture and nested scope guards implemented; original 112/113/initial-114 paths retained. Pending independent Windows build/init and local graphics tests. No installation permitted until all gates pass.

## Suspicion zone masking (114-B only)
- Native audit run 47516803295 verified RenderSceneUI -> RenderSuspiciousAreas -> DrawClientSideBuffer -> ActualDrawCall and unified.vert / suspicion_zones.frag pairing. Visual hook scoped to dedicated renderer; unsupported native contract preserves old behavior.
- Mask concealed zones using existing floor/roof and wall masks. Preserve visible zones, unrelated overlays, original gameplay, master enable/disable, frame transitions and all prior tests.
- The archived shader fixture collection predates this feature and does not include suspicion_zones.frag. Synthetic patch coverage is not native shader validation. Require actual local shader patch/compile and in-game visual tests (including disable and re-enable) before release. Check shader blending and any early output paths; no gameplay hooks.

Exact native suspicion shader supplied by user, SHA-256 `d25f3117e06521cf489a3f4ba501983c1df40aff03d0b316e0a91ddc282d18b3`. Single final color assignment; alpha modification after native fog/color math. Validate original and patched shader pair with and without FOG_OF_WAR, plus enabled/disabled and scoped/unscoped pixel tests. Local gameplay validation remains mandatory.

## 0.9.8-dev runtime diagnostic
User's 0.9.7-dev log confirms all five native checks, actual suspicion shader source patch and ready roof-direct mask at 3840x2161/MSAA4. In-game suspicion zones nevertheless remain visible in concealed areas. Bounded render-scope and draw diagnostics now report actual shader uniform values, framebuffer/viewport match, mask binding decision and native blend factors. No masking algorithm or other feature changed. Build and validate locally only; capture dk2ml.log after reproducing on the same mission before selecting a rendering fix. Remove temporary diagnostics after root cause is confirmed.

## 0.9.9-dev manual diagnostic only
Capture same-frame before/after native suspicion renderer images with Ctrl+Alt+F10. Ctrl+Alt+F9 toggles a nonpersistent diagnostic bypass of the visual-only renderer while the extension is enabled; never ship this bypass. The master disabled setting clears the bypass and preserves vanilla. No normal frame readbacks. Previous capture shows a valid mask with red output in fully concealed areas; determine whether the red output is produced by RenderSuspiciousAreas or another pass before changing rendering behavior.
