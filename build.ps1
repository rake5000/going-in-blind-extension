[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameFolder,
    [Parameter(Mandatory)][string]$GoingInBlindFolder,
    [string]$Zig='zig',
    [string]$Python='python',
    [string]$Symtest
)
$ErrorActionPreference='Stop'
$game=(Resolve-Path -LiteralPath $GameFolder).Path
$gib=(Resolve-Path -LiteralPath $GoingInBlindFolder).Path
if ($Symtest) { $Symtest=(Resolve-Path -LiteralPath $Symtest).Path }
$output=Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force -Path $output | Out-Null
$binary=Join-Path $output 'Rake5000FogOverlayMask.dll'
Push-Location (Join-Path $PSScriptRoot 'fog_overlay_mask')
try {
    & $Python ./prepare.py $game $gib
    if ($LASTEXITCODE) { throw 'Shader preparation failed.' }
    & $Zig cc -shared -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror ./fog_mask.c -o $binary -lopengl32 -luser32
    if ($LASTEXITCODE) { throw 'Plugin build failed.' }
    foreach ($test in 'test_release','test_patch','test_live') {
        if ($test -eq 'test_live') {
            & $Python ./prepare_gl.py $game $gib
            if ($LASTEXITCODE) { throw 'OpenGL fixture preparation failed.' }
        }
        $exe=Join-Path $output "$test.exe"
        & $Zig cc -target x86_64-windows-gnu -O2 -UNDEBUG -Wall -Wextra -Werror "./$test.c" -o $exe -lopengl32 -luser32 -lgdi32 -lm
        if ($LASTEXITCODE) { throw "Test build failed: $test" }
        & $exe
        if ($LASTEXITCODE) { throw "Test failed: $test" }
        if ($test -eq 'test_live') {
            foreach ($mode in '--msaa','--srgb') {
                & $exe $mode
                if ($LASTEXITCODE) { throw "Live graphics test failed: $mode" }
            }
        }
    }
} finally { Pop-Location }
if ($Symtest) {
    & $Symtest $game $binary
    if ($LASTEXITCODE) { throw 'Offline loader validation failed.' }
}

$settingsIcons=Join-Path $output 'package/textures/gui'
New-Item -ItemType Directory -Force -Path $settingsIcons | Out-Null
foreach ($state in 'normal','hover') {
    $icon=Join-Path $PSScriptRoot "package/textures/gui/gibe_settings_$state.tga"
    Copy-Item -LiteralPath $icon -Destination $settingsIcons -Force
}
