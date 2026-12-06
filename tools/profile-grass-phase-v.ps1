[CmdletBinding()]
param(
    [string]$TestExecutable = 'build\grass-phase-v-native\Release\grass_phase_v_tests.exe',
    [ValidateRange(1, 200)]
    [int]$Iterations = 25,
    [string]$OutputDirectory = 'build\grass-phase-v\profile'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repositoryRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$testPath = if ([System.IO.Path]::IsPathRooted($TestExecutable)) {
    [System.IO.Path]::GetFullPath($TestExecutable)
} else {
    [System.IO.Path]::GetFullPath((Join-Path $repositoryRoot $TestExecutable))
}
if (-not (Test-Path -LiteralPath $testPath -PathType Leaf)) {
    throw "Core test executable not found: $testPath"
}
$outputRoot = if ([System.IO.Path]::IsPathRooted($OutputDirectory)) {
    [System.IO.Path]::GetFullPath($OutputDirectory)
} else {
    [System.IO.Path]::GetFullPath((Join-Path $repositoryRoot $OutputDirectory))
}
[System.IO.Directory]::CreateDirectory($outputRoot) | Out-Null

$samples = [System.Collections.Generic.List[double]]::new()
for ($index = 0; $index -lt $Iterations; $index++) {
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    & $testPath | Out-Null
    $watch.Stop()
    if ($LASTEXITCODE -ne 0) {
        throw "Core profile iteration $index failed."
    }
    $samples.Add($watch.Elapsed.TotalMilliseconds)
}
$ordered = @($samples | Sort-Object)
$average = ($samples | Measure-Object -Average).Average
$p95Index = [math]::Min($ordered.Count - 1, [math]::Ceiling($ordered.Count * 0.95) - 1)
$report = [ordered]@{
    task = 'GRASS-008'
    kind = 'deterministic-core-microprofile'
    generated_utc = [DateTime]::UtcNow.ToString('o')
    iterations = $Iterations
    average_ms = [math]::Round($average, 4)
    p95_ms = [math]::Round($ordered[$p95Index], 4)
    max_ms = [math]::Round(($samples | Measure-Object -Maximum).Maximum, 4)
    constraints = [ordered]@{
        active_chunks_max = 25
        cache_slots = 32
        chunk_builds_per_frame_max = 1
        draw_submissions_per_visible_chunk = 1
        draw_submissions_per_plant = 0
        full_cache_rebuilds_per_frame = 0
        lod_levels = 3
        mesh_vertices_per_chunk_max = 768
        mesh_triangles_per_chunk_max = 512
    }
}
$jsonPath = Join-Path $outputRoot 'grass-phase-v-profile.json'
$markdownPath = Join-Path $outputRoot 'grass-phase-v-profile.md'
[System.IO.File]::WriteAllText($jsonPath, ($report | ConvertTo-Json -Depth 5),
    [System.Text.UTF8Encoding]::new($false))
$markdown = @"
# GRASS-008 — microprofile reproduzível

- iterações: $Iterations
- média: $($report.average_ms) ms
- p95: $($report.p95_ms) ms
- máximo: $($report.max_ms) ms
- builds de chunk por frame: <= 1
- submissões por chunk visível: 1
- submissões por planta: 0
- rebuild completo por frame: 0

Este é um microprofile sem ROM do núcleo determinístico. Tempo de GPU e frame
time real pertencem ao gate runtime e não são inferidos deste resultado.
"@
[System.IO.File]::WriteAllText($markdownPath, $markdown, [System.Text.UTF8Encoding]::new($false))
$report | ConvertTo-Json -Depth 5
