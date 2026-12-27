# Activate a previously installed release, or archive a tested build first.
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidatePattern('^\d+\.\d+\.\d+$')]
    [string]$Version,
    [switch]$Install,
    [string]$Root = (Join-Path $env:LOCALAPPDATA 'Programs\wimd')
)
$ErrorActionPreference = 'Stop'
$archive = Join-Path $Root "releases\v$Version"
$reader = "wimd-$Version.exe"
$files = [ordered]@{
    'licenses\MD4C.md' = 'licenses\MD4C.md'
    'wimd-mermaid.exe' = 'wimd-mermaid.exe'
    'wimd.exe' = $reader
}

function Assert-Package([string]$Path) {
    foreach ($name in $files.Values) {
        if (!(Test-Path -LiteralPath (Join-Path $Path $name) -PathType Leaf)) {
            throw "Missing $name in $Path"
        }
    }
    $info = (Get-Item -LiteralPath (Join-Path $Path $reader)).VersionInfo
    if ($info.ProductVersion -ne $Version -or $info.OriginalFilename -ne $reader) {
        throw "Expected a wimd $Version release, not a local or differently versioned build."
    }
}

if ($Install) {
    $source = Join-Path $PSScriptRoot "..\out\release\v$Version"
    Assert-Package $source
    if (Test-Path -LiteralPath $archive) {
        Assert-Package $archive
        foreach ($name in $files.Values) {
            $old = Get-FileHash -LiteralPath (Join-Path $archive $name)
            $new = Get-FileHash -LiteralPath (Join-Path $source $name)
            if ($old.Hash -ne $new.Hash) {
                throw "v$Version is already archived with different content. Bump the project version."
            }
        }
    } else {
        $stage = "$archive-$([guid]::NewGuid())"
        New-Item -ItemType Directory -Force -Path "$stage\licenses" | Out-Null
        try {
            foreach ($name in $files.Values) {
                Copy-Item -LiteralPath (Join-Path $source $name) -Destination (Join-Path $stage $name)
            }
            [IO.Directory]::Move($stage, $archive)
        } finally {
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
        }
    }
}

Assert-Package $archive
$running = Get-Process -Name wimd,wimd-mermaid -ErrorAction SilentlyContinue |
    Where-Object { $_.Path -in @("$Root\wimd.exe", "$Root\wimd-mermaid.exe") }
if ($running) { throw 'Close the installed wimd reader before switching releases.' }

# Keep Explorer's path stable. Replace the reader last, restoring the old
# helper and license if a file is locked during the switch.
New-Item -ItemType Directory -Force -Path "$Root\licenses" | Out-Null
$changed = @()
$work = Join-Path $Root ("switch-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
try {
    foreach ($name in $files.Keys) {
        $target = Join-Path $Root $name
        $backup = Join-Path $work ([IO.Path]::GetFileName($name))
        $temp = "$backup.new"
        Copy-Item -LiteralPath (Join-Path $archive $files[$name]) -Destination $temp
        if (Test-Path -LiteralPath $target) {
            [IO.File]::Replace($temp, $target, $backup)
        } else {
            [IO.File]::Move($temp, $target)
        }
        $changed += $name
    }
} catch {
    foreach ($name in $changed) {
        $backup = Join-Path $work ([IO.Path]::GetFileName($name))
        $target = Join-Path $Root $name
        if (Test-Path -LiteralPath $backup) {
            Copy-Item -LiteralPath $backup -Destination $target -Force
        } else {
            Remove-Item -LiteralPath $target
        }
    }
    throw
} finally {
    Remove-Item -LiteralPath $work -Recurse -Force
}
Write-Output "Active: wimd $Version ($Root\wimd.exe)"
