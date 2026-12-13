# Run after a Release build, from Developer PowerShell.
[CmdletBinding()]
param([string]$CMake = 'cmake')

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'bin/Release'
$destination = Join-Path $root ('build/Windows-x64-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $destination | Out-Null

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

# Generate each cache only from approved tracked artwork and sounds.
foreach ($theme in 'Pulse','Neon') {
    $pack = Join-Path $destination "Themes/$theme"
    New-Item -ItemType Directory -Path $pack | Out-Null
    $files = git -C $root ls-files -- "Themes/$theme"
    if ($LASTEXITCODE -ne 0 -or !$files) { throw "Cannot enumerate $theme files" }
    $audio = if ($theme -eq 'Pulse') { 'pulse-hit' } else { 'charge|coil|feed|launch|night-run|return|strike' }
    foreach ($file in $files) {
        if ($file -notmatch "^Themes/$theme/(theme\.json|($audio)\.wav|[a-z0-9_.-]+\.(bmp|png))$") {
            throw "Review the new theme file before staging it: $file"
        }
        $source = Get-Item -LiteralPath (Join-Path $root $file)
        if ($source.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unexpected link: $file" }
        Copy-Item -LiteralPath $source.FullName -Destination $pack
    }
    & $CMake "-DPACK=$pack" -P (Join-Path $root 'CMakeModules/PackMedia.cmake')
    if ($LASTEXITCODE -ne 0) { throw "Could not generate the $theme media cache" }
}
$archive = "$destination.zip"
Compress-Archive -LiteralPath (Get-ChildItem -LiteralPath $destination).FullName -DestinationPath $archive
Write-Output $archive
