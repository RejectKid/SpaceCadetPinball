# Run after a Release build, from Developer PowerShell.
[CmdletBinding()]
param([string]$CMake = 'cmake')

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'bin/Release'
$destination = Join-Path $root ('build/Windows-x64-' + [guid]::NewGuid().ToString('N'))
$pack = Join-Path $destination 'Themes/Pulse'
New-Item -ItemType Directory -Path $pack | Out-Null

# Never copy the build directory wholesale. It may contain local table data.
foreach ($name in 'SpaceCadetPinball.exe','SDL2.dll','SDL2_mixer.dll') {
    Copy-Item -LiteralPath (Join-Path $build $name) -Destination $destination
}
foreach ($name in 'SDL2','SDL2_mixer') {
    Copy-Item -LiteralPath (Join-Path $root "Libs/$name/LICENSE.txt") -Destination (Join-Path $destination "$name-LICENSE.txt")
}
New-Item -ItemType Directory -Path (Join-Path $destination 'Doc') | Out-Null
foreach ($name in 'LICENSE','ROADMAP.md','Doc/Windows-build.md','Doc/Texture-packs.md') {
    Copy-Item -LiteralPath (Join-Path $root $name) -Destination (Join-Path $destination $name)
}

Copy-Item -LiteralPath (Join-Path $root 'Doc/Play-Windows.md') -Destination (Join-Path $destination 'README.md')

# Rebuild the cache from this exact list so untracked media cannot leak into it.
$files = git -C $root ls-files -- Themes/Pulse
if ($LASTEXITCODE -ne 0 -or !$files) { throw 'Cannot enumerate Pulse files' }
foreach ($file in $files) {
    if ($file -notmatch '^Themes/Pulse/(theme\.json|pulse-hit\.wav|[a-z0-9_.-]+\.(bmp|png))$') {
        throw "Review the new Pulse file before staging it: $file"
    }
    $source = Get-Item -LiteralPath (Join-Path $root $file)
    if ($source.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unexpected link: $file" }
    Copy-Item -LiteralPath $source.FullName -Destination $pack
}
& $CMake "-DPACK=$pack" -P (Join-Path $root 'CMakeModules/PackMedia.cmake')
if ($LASTEXITCODE -ne 0) { throw 'Pulse media cache failed' }
$archive = "$destination.zip"
Compress-Archive -LiteralPath (Get-ChildItem -LiteralPath $destination).FullName -DestinationPath $archive
Write-Output $archive
