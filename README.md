# Rake5000 Going In Blind Extension

A native Door Kickers 2 Modloader plugin that extends Going In Blind by hiding field-of-view fill, grenade areas, and grenade throw trajectories over concealed interiors. On the guarded 1.14-B build it also masks suspicion zones and grenade effect radius rings in concealed areas while preserving normal sound radius rings. Supports Door Kickers 2 builds 112, 113 and 114 with Modloader API 3. 0.9.37-dev adds a candidate for the exact 1.15 Steam build 27417332; shader composition, direct GL draw coverage and optional suspicion/ring attribution require local validation. The 114-B native renderer remains supported. The extension's setting is available in Modloader.

On Windows, run `./build.ps1 -GameFolder <DK2 folder> -GoingInBlindFolder <local Going In Blind mod folder>` with Zig and Python on PATH. Use `-Zig` or `-Python` to select an executable. The build reads local assets to generate its shader input and regression fixtures. It produces `build/Rake5000FogOverlayMask.dll` and runs shader and OpenGL tests. Pass `-Symtest` with the Modloader SDK tool path for offline plugin validation.

The base game and Going In Blind assets are supplied by the local installations. Generated fixtures and binaries are ignored by Git. The bundled Modloader SDK header carries its MIT notice in enemy_autopause/sdk/LICENSE.

Build and validate locally; do not trigger GitHub Actions. Use the unified local installer (`Update DK2 Mods.cmd -Module GIB`) in the development workspace; `dev` is the development branch and `main` contains validated releases. The plugin filename and settings identity match existing installs.

## License

Rake5000 source, tests and build scripts use [PolyForm Noncommercial 1.0.0](PolyForm-Noncommercial-1.0.0.txt). See [LICENSE](LICENSE) for the required copyright notice. The bundled DK2 Modloader SDK header retains its MIT license. Base game and Going In Blind assets are not covered by this license.

On the guarded 1.14-B renderer, 0.9.36-dev uses a camera-independent map-space concealment texture for the existing overlay consumers. The single-sample 2048-square mask reuses native fog and interior coverage; older renderer contracts retain screen-space masking. This candidate requires local graphics and tilted-camera validation.

0.9.37-dev keeps the 0.9.36-dev map mask, scene depth and native-height roof supplement. On 115, shader composition is hooked before the CRC at the two audited AppendShaderAndIncludes call sites. Wrapper and scoped direct GL draws are separate routes. The 115 readiness line is emitted only after the required deferred shader hooks are installed. Local regression and runtime verification are pending.

0.9.38-dev restores the historical installer-facing regression PASS marker, retains the separate 115 executable rejection check, and adds an unsupported-version check. No rendering or shader behavior changes.

0.9.39-dev derives the exact game PE from the mapped native symbol rather than the host process executable. The SDK's offline image has unresolved imports and never receives PLUGINS_LOADED; validate the exact OpenGL call/IAT slots and exercise deferred hook registration via the tester's stubs, retaining the actual resolved import checks and deferred event order in game. Offline readiness is not runtime validation.

0.9.40-dev corrects the fragment composition call-window byte at RVA 0x1c9252 (0xBD, not 0x9D) and adds precise native guard diagnostics. All six byte windows and sixteen direct call targets were compared with the pinned 115 research. No rendering changes.

0.9.41-dev extends the manual Ctrl+Alt+F9 trace with the bound native-height roof concealment/depth texel and CPU-estimated surface match decision. No rendering changes from 0.9.40-dev.

0.9.42-dev fixes the Windows header `near`/`far` macro collision in the new roof-trace regression fixture. Diagnostic and rendering behavior are unchanged.

0.9.43-dev removes the unsuccessful native-height roof supplement and restores grenade-only world-space boundary sampling with an 8 cm radius, based on the 115 diagnostic measurements. The primary map mask, actual scene depth, all 115 native bindings and manual scene/map trace remain intact. No additional roof pass or supplemental texture.

0.9.44-dev temporarily increases the reconstructed grenade-only boundary sampling radius from 8 cm to 25 cm for maintainer diagnostics. Not a validated release correction. All other rendering paths remain unchanged.

0.9.45-dev provides a temporary in-game GIBe grenade mask debug window (Ctrl+Alt+F10). The slider adjusts the existing world-space expansion in 1 cm increments from 0 to 50 cm, applying on subsequent reconstructed grenade draws without shader reload or map restart. Default 25 cm; session-only, resets on game restart. Ctrl+Alt+F9 records the active radius. No QOL dependency.
