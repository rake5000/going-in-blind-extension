# Rake5000 Going In Blind Extension

A native Door Kickers 2 Modloader plugin that extends Going In Blind by hiding field-of-view fill, grenade areas, and grenade throw trajectories over concealed interiors. Supports Door Kickers 2 builds 112, 113, 114 and the exact reviewed 1.15 Steam build 27417332 with Modloader API 3. The extension's setting is available in Modloader. The 1.15 release candidate retains native overlay masking, including suspicion zones and supported grenade effect radius draws, with normal sound circles unchanged.

On Windows, run `./build.ps1 -GameFolder <DK2 folder> -GoingInBlindFolder <local Going In Blind mod folder>` with Zig and Python on PATH. Use `-Zig` or `-Python` to select an executable. The build reads local assets to generate its shader input and regression fixtures. It produces `build/Rake5000FogOverlayMask.dll` and runs shader and OpenGL tests. Pass `-Symtest` with the Modloader SDK tool path for offline plugin validation.

The base game and Going In Blind assets are supplied by the local installations. Generated fixtures and binaries are ignored by Git. The bundled Modloader SDK header carries its MIT notice in enemy_autopause/sdk/LICENSE.

Build and validate locally; do not trigger GitHub Actions. Use the unified local installer (`Update DK2 Mods.cmd -Module GIB`) in the development workspace; `dev` is the development branch and `main` contains validated releases. The plugin filename and settings identity match existing installs.

## License

Rake5000 source, tests and build scripts use [PolyForm Noncommercial 1.0.0](PolyForm-Noncommercial-1.0.0.txt). See [LICENSE](LICENSE) for the required copyright notice. The bundled DK2 Modloader SDK header retains its MIT license. Base game and Going In Blind assets are not covered by this license.


## 0.9.46-dev release candidate

- DK2 1.15 renderer and shader composition compatibility; preserves earlier renderer support.
- Camera-independent concealment mask on the reviewed map-space renderers, including tilted-camera support and native scene-depth reconstruction for grenade areas.
- No temporary debug hotkeys, diagnostic window, supplemental roof pass or boundary expansion.
- Known limitation: small grenade highlight leaks at concealed exterior wall caps when viewed from inside at a very low camera angle ([backlog #35](https://github.com/rake5000/dk2-backlog/issues/35)). The 25 cm workaround overmasked nearby discovered areas and is intentionally excluded.
- Local release-candidate validation pending.
