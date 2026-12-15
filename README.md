# Rake5000 Going In Blind Extension

A native Door Kickers 2 Modloader plugin that extends Going In Blind by hiding field-of-view fill, grenade areas, and grenade throw trajectories over concealed interiors. On the guarded 1.14-B build it also masks suspicion zones and grenade effect radius rings in concealed areas while preserving normal sound radius rings. Supports Door Kickers 2 builds 112, 113 and 114 with Modloader API 3; suspicion and grenade ring masking require the verified 114-B native renderer. The extension's setting is available in Modloader.

On Windows, run `./build.ps1 -GameFolder <DK2 folder> -GoingInBlindFolder <local Going In Blind mod folder>` with Zig and Python on PATH. Use `-Zig` or `-Python` to select an executable. The build reads local assets to generate its shader input and regression fixtures. It produces `build/Rake5000FogOverlayMask.dll` and runs shader and OpenGL tests. Pass `-Symtest` with the Modloader SDK tool path for offline plugin validation.

The base game and Going In Blind assets are supplied by the local installations. Generated fixtures and binaries are ignored by Git. The bundled Modloader SDK header carries its MIT notice in enemy_autopause/sdk/LICENSE.

Build and validate locally; do not trigger GitHub Actions. Use the unified local installer (`Update DK2 Mods.cmd -Module GIB`) in the development workspace; `dev` is the development branch and `main` contains validated releases. The plugin filename and settings identity match existing installs.

## License

Rake5000 source, tests and build scripts use [PolyForm Noncommercial 1.0.0](PolyForm-Noncommercial-1.0.0.txt). See [LICENSE](LICENSE) for the required copyright notice. The bundled DK2 Modloader SDK header retains its MIT license. Base game and Going In Blind assets are not covered by this license.

On the guarded 1.14-B renderer, 0.9.29-dev uses a camera-independent map-space concealment texture for the existing overlay consumers. The single-sample 2048-square mask reuses native fog and interior coverage; older renderer contracts retain screen-space masking. This candidate requires local graphics and tilted-camera validation.
