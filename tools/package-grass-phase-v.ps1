[CmdletBinding()]
param(
    [string]$ProviderDirectory = 'build\grass-phase-v-native\mod\provider',
    [Parameter(Mandatory = $true)]
    [string]$Validator,
    [Parameter(Mandatory = $true)]
    [string]$LayoutHeader,
    [Parameter(Mandatory = $true)]
    [string]$HostExecutable,
    [Parameter(Mandatory = $true)]
    [string]$HostRepository,
    [string]$OutputDirectory = 'build\grass-phase-v'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression

function Resolve-FromRepository([string]$Path, [string]$RepositoryRoot) {
    if ([System.IO.Path]::IsPathRooted($Path)) { return [System.IO.Path]::GetFullPath($Path) }
    return [System.IO.Path]::GetFullPath((Join-Path $RepositoryRoot $Path))
}
function Resolve-InputFile([string]$Path, [string]$Label) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "$Label not found: $Path" }
    return (Resolve-Path -LiteralPath $Path).Path
}
function Assert-ChildPath([string]$Path, [string]$Parent, [string]$Label) {
    $prefix = $Parent.TrimEnd([System.IO.Path]::DirectorySeparatorChar) + [System.IO.Path]::DirectorySeparatorChar
    if (-not $Path.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "$Label must remain inside repository: $Path"
    }
}
function Write-Utf8NoBom([string]$Path, [string]$Content) {
    [System.IO.File]::WriteAllText($Path, $Content, [System.Text.UTF8Encoding]::new($false))
}
function New-DeterministicZip([string]$Source, [string]$Destination) {
    if (Test-Path -LiteralPath $Destination) { Remove-Item -LiteralPath $Destination -Force }
    $stream = [System.IO.File]::Open($Destination, [System.IO.FileMode]::CreateNew)
    try {
        $archive = [System.IO.Compression.ZipArchive]::new($stream, [System.IO.Compression.ZipArchiveMode]::Create)
        try {
            foreach ($file in (Get-ChildItem -LiteralPath $Source -Recurse -File | Sort-Object FullName)) {
                $relative = $file.FullName.Substring($Source.Length + 1).Replace('\', '/')
                $entry = $archive.CreateEntry($relative, [System.IO.Compression.CompressionLevel]::Optimal)
                $entry.LastWriteTime = [DateTimeOffset]::new(2000, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
                $input = [System.IO.File]::OpenRead($file.FullName)
                $output = $entry.Open()
                try { $input.CopyTo($output) } finally { $output.Dispose(); $input.Dispose() }
            }
        } finally { $archive.Dispose() }
    } finally { $stream.Dispose() }
}

$repositoryRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$sourceRoot = Join-Path $repositoryRoot 'examples\grass-004-008-dynamic-vegetation'
$manifest = Join-Path $sourceRoot 'manifest.toml'
$versionMatch = [regex]::Match((Get-Content -LiteralPath $manifest -Raw), '(?m)^version\s*=\s*"([0-9]+\.[0-9]+\.[0-9]+)"\s*$')
if (-not $versionMatch.Success) { throw "Invalid version in $manifest" }
$version = $versionMatch.Groups[1].Value
$assetRoot = Join-Path $repositoryRoot 'assets\vegetation'
$plan = Join-Path $repositoryRoot 'docs\plans\hyrule-field-dynamic-vegetation\grass-004-008.md'
$providerRoot = Resolve-FromRepository $ProviderDirectory $repositoryRoot
$packageRoot = Resolve-FromRepository $OutputDirectory $repositoryRoot
Assert-ChildPath $packageRoot $repositoryRoot 'Output directory'

$providerDll = Resolve-InputFile (Join-Path $providerRoot 'linkspan_grass_phase_v.dll') 'Phase V provider DLL'
$validatorExe = Resolve-InputFile (Resolve-FromRepository $Validator $repositoryRoot) 'Link-Span validator'
$layoutFile = Resolve-InputFile (Resolve-FromRepository $LayoutHeader $repositoryRoot) 'Layout id header'
$hostExe = Resolve-InputFile (Resolve-FromRepository $HostExecutable $repositoryRoot) 'Host executable'
$hostRepo = [System.IO.Path]::GetFullPath($HostRepository)
if (-not (Test-Path -LiteralPath (Join-Path $hostRepo '.git'))) { throw "Host repository not found: $hostRepo" }

[System.IO.Directory]::CreateDirectory($packageRoot) | Out-Null

& (Join-Path $PSScriptRoot 'check-grass-original-assets.ps1') -AssetDirectory $assetRoot `
    -OutputPath (Join-Path $packageRoot 'asset-audit.json') | Out-Null

$layoutText = Get-Content -LiteralPath $layoutFile -Raw
$layoutMatch = [regex]::Match($layoutText, 'LINKSPAN_OOT_LAYOUT_ID "([0-9a-f]{64})"')
if (-not $layoutMatch.Success) { throw "Layout id not found in $layoutFile" }
$layoutId = $layoutMatch.Groups[1].Value
$layoutShort = $layoutId.Substring(0, 8)
# SDK v1 (D15): o host_layout_id do manifesto tem de ser o do SDK contra o qual a DLL foi compilada.
$declaredLayout = [regex]::Match((Get-Content -LiteralPath $manifest -Raw), '(?m)^host_layout_id = "([0-9a-f]{64})"').Groups[1].Value
if ($declaredLayout -ne $layoutId) { throw "manifest.toml host_layout_id ($declaredLayout) differs from $layoutFile ($layoutId)" }
$hostHead = (& git -C $hostRepo rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not resolve host HEAD.' }

$stageParent = Join-Path $packageRoot 'staging'
$stage = Join-Path $stageParent 'grass-phase-v'
Assert-ChildPath $stageParent $repositoryRoot 'Staging directory'
if (Test-Path -LiteralPath $stageParent) { Remove-Item -LiteralPath $stageParent -Recurse -Force }
foreach ($directory in @('provider', 'config', 'assets\vegetation', 'docs', 'provenance')) {
    [System.IO.Directory]::CreateDirectory((Join-Path $stage $directory)) | Out-Null
}
Copy-Item -LiteralPath $manifest -Destination (Join-Path $stage 'manifest.toml')
Copy-Item -LiteralPath (Join-Path $sourceRoot 'main.lua') -Destination (Join-Path $stage 'main.lua')
Copy-Item -LiteralPath (Join-Path $sourceRoot 'config\presets.toml') -Destination (Join-Path $stage 'config\presets.toml')
Copy-Item -LiteralPath $providerDll -Destination (Join-Path $stage 'provider\linkspan_grass_phase_v.dll')
Copy-Item -LiteralPath (Join-Path $sourceRoot 'README.md') -Destination (Join-Path $stage 'docs\README.md')
Copy-Item -LiteralPath $plan -Destination (Join-Path $stage 'docs\GRASS-004-008.md')
Get-ChildItem -LiteralPath $assetRoot | Copy-Item -Destination (Join-Path $stage 'assets\vegetation') -Recurse
foreach ($profileFile in @('grass-phase-v-profile.json', 'grass-phase-v-profile.md')) {
    $candidate = Join-Path $packageRoot "profile\$profileFile"
    if (Test-Path -LiteralPath $candidate) { Copy-Item -LiteralPath $candidate -Destination (Join-Path $stage "provenance\$profileFile") }
}
Copy-Item -LiteralPath (Join-Path $packageRoot 'asset-audit.json') -Destination (Join-Path $stage 'provenance\asset-audit.json')

$provenance = [ordered]@{
    task = 'GRASS-004-008'
    version = $version
    linkspan_head = (& git -C $repositoryRoot rev-parse HEAD).Trim()
    linkspan_dirty = [bool](@(& git -C $repositoryRoot status --porcelain).Count)
    host_head = $hostHead
    host_dirty = [bool](@(& git -C $hostRepo status --porcelain).Count)
    host_executable = $hostExe
    host_executable_sha256 = (Get-FileHash -LiteralPath $hostExe -Algorithm SHA256).Hash
    provider_sha256 = (Get-FileHash -LiteralPath $providerDll -Algorithm SHA256).Hash
    layout = $layoutId
}
Write-Utf8NoBom (Join-Path $stage 'provenance\build.json') ($provenance | ConvertTo-Json -Depth 4)

$package = Join-Path $packageRoot "Hyrule-Field-Dynamic-Vegetation-$version-phase-v-layout-$layoutShort.shipmod"
New-DeterministicZip $stage $package
& $validatorExe $package
if ($LASTEXITCODE -ne 0) { throw 'Invalid GRASS Phase V package.' }

$contents = @(Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName | ForEach-Object {
    [ordered]@{
        path = $_.FullName.Substring($stage.Length + 1).Replace('\', '/')
        size = $_.Length
        sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
    }
})
$report = [ordered]@{
    task = 'GRASS-004-008'
    package = [System.IO.Path]::GetFileName($package)
    size = (Get-Item -LiteralPath $package).Length
    sha256 = (Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash
    layout = $layoutId
    host_head = $hostHead
    contents = $contents
}
$reportPath = [System.IO.Path]::ChangeExtension($package, '.contents.json')
Write-Utf8NoBom $reportPath ($report | ConvertTo-Json -Depth 5)
$report | ConvertTo-Json -Depth 5
