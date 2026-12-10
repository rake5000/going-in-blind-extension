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

## 0.9.10-dev diagnostic
The previous manual bypass and paired screenshot capture are removed. A normal capture showed identical images immediately before and after the dedicated suspicion renderer, and bypassing it did not remove the red regions. Ctrl+Alt+F9 traces a single game frame at the mouse position, with default-framebuffer pixel color changes, shader program and native caller RVA. Only manual tracing uses readbacks; never ship this diagnostic in a release. Local regression and in-game validation are required.

## 0.9.11-dev diagnostic
Selected concealed red pixel becomes red during the scene blend/effects stage (draw 431 through DrawVertexArray), and is then darkened by RenderVolumetricHumanFOV (native return RVA 0x147bae). RenderSceneUI does not change it. The next one-frame trace adds the caller of DrawVertexArray and records native RequestShader handles/path names. The shader manager table and program-ID access are guarded by exact 114-B machine code; diagnostic reads use ReadProcessMemory. If available, actual retained GL fragment sources are logged for changed draws. No new masking behavior or rendering hooks outside the diagnostic is introduced. Local build and actual trace remain required.

## 0.9.12-dev targeted blend masking candidate
0.9.11 runtime trace: RenderObjectsBatches (RVA 0x13c680), call at 0x13cafc (return 0x13cb01), DrawVertexArray, program 171, native handle 156, unified.vert/unified.frag, flags 0x1400000; subsequent fov_grain draw only darkened the red. PDB public symbol and exact archived PE instructions confirm the batch pass 1 call at RenderSceneBlendAndEffects+0x78f and shader-handle load at batch+0x19d. Native roof capture at 0x158d0a is reached from RenderSceneSolid+0x22b before blend. Candidate requires the exact guarded batch call site, pass, shader path and flags, native normal or premultiplied alpha blending, fresh GPU mask and compatible viewport. Shader injection is conditional on the textured vertex-multiply unlit variant; one early resolve is reused in UI. Do not equate this shared material variant with a uniquely identified suspicion texture: verify other overlays, revealed zones, extension disable, existing consumers and multiple missions. Temporary one-frame trace and bounded candidate logging remain for validation only. Local build, OpenGL tests and in-game validation mandatory; no GitHub workflows.

## 0.9.13-dev release cleanup
User confirmed all seven in-game regression checks for 0.9.12-dev (concealed/revealed suspicion zones, disabled vanilla rendering, FOV, grenade areas, throw trajectories, other overlays). Retain both guarded consumers and the exact native batch shader selector; remove RenderGame trace hook, single-pixel readbacks, shader-source logging, runtime framebuffer export and diagnostic hotkeys. Wall export remains offline test-only. Early resolve is reused by UI via live.ready, and existing consumer restoration resets flags and texture/sampler bindings. The cleanup candidate requires local build, OpenGL regression tests, loader initialization and a final in-game smoke test; do not claim those tests ran until verified.

## 0.9.13 release
User confirmed the cleaned 0.9.13-dev candidate works in game after local installation. Promote that exact implementation to 0.9.13; only the native manifest version, startup version string and this release record change. Build and validate the release DLL locally before Workshop publication. No CI builds or external build artifacts are required.

## 0.9.14-dev grenade ring diagnostic (not a release)
Restore the previously tested manual Ctrl+Alt+F9 single-pixel draw attribution from cf7bf29 on top of 0.9.13, reusing the production shader handle registry. Report texture unit 0 ID, shader and native caller for changed draws. No new masking behavior, no shader edits, no sound radius changes; no readbacks on ordinary frames. Remove diagnostic before release. Local compilation and in-game trace required; no CI.

## 0.9.15-dev grenade effect ring masking
Two grenade traces (draw 118) on 114-B identify unified.vert / sound_circle.frag, parent return RVA 0x15a5aa, area scope 1. Independent normal sound trace (draw 110) identifies the same shader, parent return RVA 0x1687cd, area scope 0. Reuse patch_alpha and the existing GPU mask with separate rakeGrenadeRing opt-in, enabled only at the verified grenade parent call inside RenderAreaHighlights. Normal sound circles retain original output. No new hooks, no new mask, no runtime readback or diagnostic hotkeys. The native rel32 call is checked before patching; if unsupported retain vanilla circles. Actual local build and in-game validation pending; verify revealed/concealed and partially revealed grenade previews, vanilla sound circles, master toggle, and prior masking. Development on dev only; no CI.

## 0.9.15 release
User confirmed 0.9.15-dev (f22750d3067b8c0f01588f5032e38e4b90f3bba4) works in game on 2026-12-07. Promote the tested implementation unchanged: update the manifest and startup version to 0.9.15 and document the new feature. The temporary pixel trace and hotkey were already removed in the tested candidate; retain bounded startup compatibility and mask readiness logging. Rebuild and verify the release DLL locally before publishing to Workshop. Individual checklist results were not separately recorded. No CI.

## 0.9.16-dev non-MSAA / FXAA compatibility candidate
User reproduced failure with FXAA and no AA, while MSAA 2x and 4x work. Existing single-sample window fixture passes the intended mask algorithm but does not cover offscreen game targets. The direct roof route previously required framebuffer 0 and a previous UI observation; the candidate records the actual target before the guarded native roof call, verifies it after the call, and records the native UI target independently. Batch masking remains tied to the scene target; all consumers require matching viewport and fresh coverage. Preserve existing sample-location handling, fast roof-only pass, zero CPU readback, and surface fallback test route. Add real OpenGL single-sample offscreen scene/UI target regression, target mismatch and viewport rejection, scene state preservation and stale-mask checks. Bounded logs include scene/UI FBO IDs. This is a source-based fix for the framebuffer assumption, not yet confirmation of the actual FXAA frame ordering. Run local build/regressions and test all four AA modes in game, including changing modes and restarting missions. No CI, no deployment changes; keep main at the validated release.

## 0.9.17-dev standard MSAA fallback
User verified 0.9.16-dev in game with no AA, FXAA, MSAA 2x and 4x. The other player reports MSAA 4x, borderless 1366x768; reason 4 indicates unavailable programmable sample locations or unsupported grid, independently of the framebuffer fix. The shipping direct roof route now checks the advertised ARB extension and optional entry points, retains exact alignment where supported, otherwise uses a standard fixed-sample MSAA R8 texture and the existing GPU resolve. Unsupported grid/query or aligned allocation failure falls back; successful ordinary allocation is cached separately from programmed mode. The historical scene-copy route remains strict because it copies native multisampled color/depth/stencil. Exact subpixel coverage parity is not guaranteed on the standard route. Add forced standard-path regression on an ARB-capable MSAA fixture, including same-size transitions, resolved mask pixels, consumer output and state checks. The existing surface-mode MSAA fixture still requires ARB support; forced fallback testing does not substitute for testing on the affected player's actual GPU. Local build and all AA modes plus affected hardware confirmation pending. No CI or deployment changes.

## 0.9.17 release
On 2026-12-09 the user confirmed 0.9.17-dev (d37dbf2caac0b9a87ea1ccd0931d099f7e6c1d5a) works in game with all four AA modes: disabled, FXAA, MSAA 2x and MSAA 4x. Promote the tested implementation unchanged except for native manifest and startup version strings. The user explicitly requested Workshop publication to enable testing on the affected player's system; that GPU's standard-MSAA compatibility remains unconfirmed. Verify the local release build before uploading. No CI or deployment pipeline changes.

## 0.9.18-dev shared safe-hook entry validation (#29 / #30)
Local isolation: Free Camera 7 before GIBe causes fatal RenderPaths validation failure; GIBe first starts both. Squad Cutout 0.3.11 before GIBe disables optional batch suspicion masking. Reverse order restores the batch guard but suspicion zones remain visible in game, including with Free Camera disabled; disabling Squad Cutout restores visual masking. Therefore this candidate targets entry validation only, not the remaining #30 runtime shader/render conflict.

For audited 114-B RenderPaths and RenderObjectsBatches entries, preserve the original live signature fast path. For a five-byte E9 detour only, require the unchanged live suffix, exact audited RVA, matching original signature in a read-only mapping of the current executable (PE headers must match), and an existing Modloader safe-hook record via API 3 DisableHook before GIBe registers any callbacks. Modloader v2.0.2 SafeHook_SetEnabled only changes the calling owner's callbacks and rejects unknown targets; with no GIBe callbacks it leaves other plugins enabled. This is not a general detour decoder or proof against arbitrary third-party tampering. Retain all live call-site, relative address, argument and field guards. No unhooking other mods, private loader structures or GPU readbacks. Synthetic test_release covers unknown hook, bad disk signature, modified suffix and modified interior guards, plus actual read-only PE mapping in the test executable. Local build, offline symtest and in-game regression checks mandatory; no CI/deployment changes. Verify both orders with Free Camera, and both orders with Squad Cutout for startup guard behavior only. Runtime masking issue #30 remains open for separate diagnostics.

## 0.9.19-dev temporary roof capture diagnostics
With 0.9.18-dev, both previously hooked native entries pass when GIBe loads last and suspicion zones are hidden in the tested mission. Reversing order (GIBe -> Free Camera -> OVERPRESSURE -> Squad Cutout) preserves all native guards but reproduces visible suspicion zones and `Live GIB mask unavailable: reason=10`; no valid roof-direct capture is logged. Earlier 0.9.17 isolation also reproduced visual failure with OVERPRESSURE before GIBe and Squad Cutout after GIBe, Free Camera disabled. Exact failed runtime predicate still unknown. Diagnostic candidate records per-frame roof callback counts, eligibility, capture stage and existing GL state values (framebuffer, program, model uniform, VAO, coverage uniform, error) only on invalid finish, once per distinct stage. Stages: 0 no capture attempt, 1 prepare, 2 framebuffer, 3 program/model, 4 VAO, 5 coverage uniform, 6 allocation, 7 replay, 8 valid capture. No change to eligibility, native guards, render state, drawing or readback. Test same failing order and mission. Remove temporary diagnostics before release; local build/tests/symtest pending.
