# Rake5000 Going In Blind Extension

A native Door Kickers 2 Modloader plugin that extends Going In Blind by hiding field-of-view fill, grenade areas, and grenade throw trajectories over concealed interiors. The 1.14-B development candidate also masks suspicion zones; real-shader and in-game validation are required. Supports Door Kickers 2 builds 112 and 113 with Modloader API 3. The extension's setting is available in Modloader.

On Windows, run `./build.ps1 -GameFolder <DK2 folder> -GoingInBlindFolder <local Going In Blind mod folder>` with Zig and Python on PATH. Use `-Zig` or `-Python` to select an executable. The build reads local assets to generate its shader input and regression fixtures. It produces `build/Rake5000FogOverlayMask.dll` and runs shader and OpenGL tests. Pass `-Symtest` with the Modloader SDK tool path for offline plugin validation.

The base game and Going In Blind assets are supplied by the local installations. Generated fixtures and binaries are ignored by Git. The bundled Modloader SDK header carries its MIT notice in enemy_autopause/sdk/LICENSE.

For the local development workspace, the deployment selector is `maintenance/deploy.ps1 -Module FogOverlayMask`. The plugin filename and settings identity match existing installs.
