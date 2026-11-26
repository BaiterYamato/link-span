[CmdletBinding()]
param(
    [string]$AssetDirectory = 'assets\vegetation',
    [string]$OutputPath = 'build\grass-phase-v\asset-audit.json'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repositoryRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$assetRoot = if ([System.IO.Path]::IsPathRooted($AssetDirectory)) {
    [System.IO.Path]::GetFullPath($AssetDirectory)
} else {
    [System.IO.Path]::GetFullPath((Join-Path $repositoryRoot $AssetDirectory))
}
if (-not (Test-Path -LiteralPath $assetRoot -PathType Container)) {
    throw "Asset directory not found: $assetRoot"
}

$required = @(
    'origin.json',
    'grass-atlas.svg',
    'flower-atlas.svg',
    'grass-blade.mesh.toml',
    'wildflower.mesh.toml',
    'material.toml',
    'ASSET-LICENSE.md'
)
foreach ($name in $required) {
    if (-not (Test-Path -LiteralPath (Join-Path $assetRoot $name) -PathType Leaf)) {
        throw "Required original asset missing: $name"
    }
}

$origin = Get-Content -LiteralPath (Join-Path $assetRoot 'origin.json') -Raw | ConvertFrom-Json
if ($origin.origin -ne 'original-in-repository' -or $origin.rom_dependency -ne $false -or
    $origin.derived_from_game_assets -ne $false -or $origin.license -ne 'CC0-1.0') {
    throw 'origin.json does not prove an original, ROM-independent CC0 asset set.'
}

$forbiddenExtensions = @('.otr', '.o2r', '.zobj', '.rom', '.n64', '.z64', '.v64')
$forbiddenText = '(?i)(__OTR__|object_[a-z0-9_]+|gameplay_keep|baserom|rom dump)'
$files = Get-ChildItem -LiteralPath $assetRoot -Recurse -File | Sort-Object FullName
foreach ($file in $files) {
    if ($forbiddenExtensions -contains $file.Extension.ToLowerInvariant()) {
        throw "Protected or derived asset extension found: $($file.FullName)"
    }
    if ($file.Extension -in @('.json', '.svg', '.toml', '.md')) {
        $text = Get-Content -LiteralPath $file.FullName -Raw
        if ($text -match $forbiddenText) {
            throw "Possible game/ROM-derived reference found in original assets: $($file.FullName)"
        }
    }
}

$entries = @($files | ForEach-Object {
    [ordered]@{
        path = $_.FullName.Substring($assetRoot.Length + 1).Replace('\', '/')
        size = $_.Length
        sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
    }
})
$report = [ordered]@{
    task = 'GRASS-005'
    result = 'pass'
    origin = $origin.origin
    license = $origin.license
    rom_dependency = $origin.rom_dependency
    files = $entries
}
$resolvedOutput = if ([System.IO.Path]::IsPathRooted($OutputPath)) {
    [System.IO.Path]::GetFullPath($OutputPath)
} else {
    [System.IO.Path]::GetFullPath((Join-Path $repositoryRoot $OutputPath))
}
$outputDirectory = Split-Path -Parent $resolvedOutput
[System.IO.Directory]::CreateDirectory($outputDirectory) | Out-Null
[System.IO.File]::WriteAllText($resolvedOutput, ($report | ConvertTo-Json -Depth 5),
    [System.Text.UTF8Encoding]::new($false))
$report | ConvertTo-Json -Depth 5
