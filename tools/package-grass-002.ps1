[CmdletBinding()]
param(
    [string]$ProviderDirectory = 'build\grass-002-native\mod\provider',
    [Parameter(Mandatory = $true)]
    [string]$Validator,
    [Parameter(Mandatory = $true)]
    [string]$LayoutHeader,
    [string]$OutputDirectory = 'build\grass-002'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Resolve-FromRepository([string]$Path, [string]$RepositoryRoot) {
    if ([System.IO.Path]::IsPathRooted($Path)) {
        return [System.IO.Path]::GetFullPath($Path)
    }
    return [System.IO.Path]::GetFullPath((Join-Path $RepositoryRoot $Path))
}

function Resolve-InputFile([string]$Path, [string]$Label) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "$Label not found: $Path"
    }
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
    if (Test-Path -LiteralPath $Destination) {
        Remove-Item -LiteralPath $Destination -Force
    }
    $fixed = [datetime]::SpecifyKind([datetime]'2000-01-01T00:00:00', [DateTimeKind]::Utc)
    Get-ChildItem -LiteralPath $Source -Recurse -File | ForEach-Object { $_.LastWriteTimeUtc = $fixed }
    [System.IO.Compression.ZipFile]::CreateFromDirectory(
        $Source, $Destination, [System.IO.Compression.CompressionLevel]::Optimal, $false)
}

$repositoryRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$sourceRoot = Join-Path $repositoryRoot 'examples\grass-002-static-patch'
$inventory = Join-Path $repositoryRoot 'docs\plans\hyrule-field-dynamic-vegetation\inventory-grass-001.md'
$labNotes = Join-Path $repositoryRoot 'docs\plans\hyrule-field-dynamic-vegetation\grass-002-lab.md'
$providerRoot = Resolve-FromRepository $ProviderDirectory $repositoryRoot
$packageRoot = Resolve-FromRepository $OutputDirectory $repositoryRoot
Assert-ChildPath $packageRoot $repositoryRoot 'Output directory'

$providerDll = Resolve-InputFile (Join-Path $providerRoot 'linkspan_grass_002.dll') 'GRASS-002 provider DLL'
$validatorExe = Resolve-InputFile (Resolve-FromRepository $Validator $repositoryRoot) 'Link-Span validator'
$layoutFile = Resolve-InputFile (Resolve-FromRepository $LayoutHeader $repositoryRoot) 'Layout id header'
$layoutText = Get-Content -LiteralPath $layoutFile -Raw
$layoutMatch = [regex]::Match($layoutText, 'LINKSPAN_OOT_LAYOUT_ID "([0-9a-f]{64})"')
if (-not $layoutMatch.Success) {
    throw "Layout id not found in $layoutFile"
}
$layoutId = $layoutMatch.Groups[1].Value
$layoutShort = $layoutId.Substring(0, 8)

$stageParent = Join-Path $packageRoot 'staging'
$stage = Join-Path $stageParent 'grass-002'
Assert-ChildPath $stageParent $repositoryRoot 'Staging directory'
if (Test-Path -LiteralPath $stageParent) {
    Remove-Item -LiteralPath $stageParent -Recurse -Force
}
foreach ($directory in @('provider', 'docs')) {
    [System.IO.Directory]::CreateDirectory((Join-Path $stage $directory)) | Out-Null
}

Copy-Item -LiteralPath (Join-Path $sourceRoot 'manifest.toml') -Destination (Join-Path $stage 'manifest.toml')
Copy-Item -LiteralPath (Join-Path $sourceRoot 'main.lua') -Destination (Join-Path $stage 'main.lua')
Copy-Item -LiteralPath $providerDll -Destination (Join-Path $stage 'provider\linkspan_grass_002.dll')
Copy-Item -LiteralPath (Join-Path $sourceRoot 'README.md') -Destination (Join-Path $stage 'docs\README.md')
Copy-Item -LiteralPath (Resolve-InputFile $inventory 'GRASS-001 inventory') -Destination (Join-Path $stage 'docs\INVENTORY.md')
Copy-Item -LiteralPath (Resolve-InputFile $labNotes 'GRASS-002 lab notes') -Destination (Join-Path $stage 'docs\LAB.md')

Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Directory]::CreateDirectory($packageRoot) | Out-Null
$package = Join-Path $packageRoot "Hyrule-Field-Dynamic-Vegetation-0.2.0-grass002-layout-$layoutShort.shipmod"
New-DeterministicZip $stage $package

& $validatorExe $package
if ($LASTEXITCODE -ne 0) {
    throw 'Invalid GRASS-002 package.'
}

$contents = Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName | ForEach-Object {
    [ordered]@{
        path = $_.FullName.Substring($stage.Length + 1).Replace('\', '/')
        size = $_.Length
        sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
    }
}
$report = [ordered]@{
    task = 'GRASS-002'
    package = [System.IO.Path]::GetFileName($package)
    size = (Get-Item -LiteralPath $package).Length
    sha256 = (Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash
    layout = $layoutId
    contents = @($contents)
}
$reportPath = [System.IO.Path]::ChangeExtension($package, '.contents.json')
Write-Utf8NoBom $reportPath ($report | ConvertTo-Json -Depth 4)
$report | ConvertTo-Json -Depth 4
