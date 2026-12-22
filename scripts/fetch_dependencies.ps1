<#
.SYNOPSIS
    Fetches the pinned third-party dependencies into External/.

.DESCRIPTION
    JUCE   9.0.7   https://github.com/juce-framework/JUCE   (AGPLv3 or commercial JUCE 9 licence; see docs/ARCHITECTURE.md, "Licenze")
    Catch2 v3.16.1 https://github.com/catchorg/Catch2       (BSL-1.0, tests only)
    clap-juce-extensions cacbc07 (2026-12-14) https://github.com/free-audio/clap-juce-extensions (MIT, with the
                         clap and clap-helpers submodules, MIT): the CLAP format. Pinned to a commit: the
                         last tag (0.26.0) does not build with JUCE 9.

    The VST3 SDK headers used by the plugin client are the ones vendored inside JUCE.
#>
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$ext  = Join-Path $root 'External'
New-Item -ItemType Directory -Force -Path $ext | Out-Null

$deps = @(
    @{ Name = 'JUCE';   Url = 'https://github.com/juce-framework/JUCE.git'; Tag = '9.0.7'   },
    @{ Name = 'Catch2'; Url = 'https://github.com/catchorg/Catch2.git';     Tag = 'v3.16.1' },
    @{ Name = 'clap-juce-extensions'; Url = 'https://github.com/free-audio/clap-juce-extensions.git'; Commit = 'cacbc07d54a86f35c2c4430ab37cdb57b6b746da' }
)

foreach ($d in $deps) {
    $dest = Join-Path $ext $d.Name
    if (Test-Path (Join-Path $dest 'CMakeLists.txt')) {
        Write-Host "$($d.Name) already present in $dest"
        continue
    }
    Write-Host "Cloning $($d.Name) $($d.Tag)$($d.Commit) ..."
    if ($d.Commit) {
        git clone --filter=blob:none $d.Url $dest
        if ($LASTEXITCODE -eq 0) { git -C $dest -c advice.detachedHead=false checkout $d.Commit }
        if ($LASTEXITCODE -eq 0) { git -C $dest submodule update --init --recursive --depth 1 }
    } else {
        git -c advice.detachedHead=false clone --depth 1 --branch $d.Tag $d.Url $dest
    }
    if ($LASTEXITCODE -ne 0) { throw "git clone failed for $($d.Name)" }
}
Write-Host 'Dependencies ready.'
