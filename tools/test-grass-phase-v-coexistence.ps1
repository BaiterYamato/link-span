[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$SessionId,
    [Parameter(Mandatory)][string[]]$Packages,
    [Parameter(Mandatory)][string[]]$ExpectedModIds,
    [string]$RuntimeRoot = 'build\grass-phase-v\runtime-install-baf60220',
    [string]$EvidenceDirectory = 'build\grass-phase-v\evidence\coexistence',
    [string]$HostRoot = '..\OOT-GRASS-HOST-001',
    [string]$ExpectedExeSha256 = '2DB617ED703A936239A6B81C8C8E1E679A5A3BC60AEC739ED7491D4DA2B25A88'
)

# GRASS-008: smoke real reproduzivel para uma linha da matriz de convivencia.
# O runtime e isolado; save e configuracao voltam aos hashes anteriores mesmo se o smoke falhar.

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Resolve-ExistingFile([string]$Path, [string]$Label) {
    $full = [System.IO.Path]::GetFullPath($Path)
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
        throw "$Label inexistente: $full"
    }
    return $full
}

function Assert-ChildPath([string]$Child, [string]$Parent, [string]$Label) {
    $fullChild = [System.IO.Path]::GetFullPath($Child)
    $fullParent = [System.IO.Path]::GetFullPath($Parent).TrimEnd('\') + '\'
    if (-not $fullChild.StartsWith($fullParent, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "$Label fora do runtime isolado: $fullChild"
    }
}

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$runtime = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $RuntimeRoot))
$evidence = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $EvidenceDirectory))
$hostRootPath = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $HostRoot))
$mods = Join-Path $runtime 'mods'
$cache = Join-Path $mods '.shiplua-cache'
$disabledMods = Join-Path $mods '.shiplua-disabled'
$save = Join-Path $runtime 'Save\file1.sav'
$config = Join-Path $runtime 'shipofharkinian.json'
$exe = Resolve-ExistingFile (Join-Path $runtime 'soh.exe') 'Executavel'
$log = Join-Path $runtime 'logs\Ship of Harkinian.log'
$bootstrap = Resolve-ExistingFile (Join-Path $hostRootPath 'soh\soh\ShipLuaBootstrap.cpp') 'Bootstrap'
$prepare = Resolve-ExistingFile 'C:\Users\leolo\.codex\skills\soh-runtime-playtest\scripts\prepare-runtime-session.ps1' 'Preparador de runtime'
$finish = Resolve-ExistingFile 'C:\Users\leolo\.codex\skills\soh-runtime-playtest\scripts\finish-runtime-session.ps1' 'Finalizador de runtime'
$inputSource = Resolve-ExistingFile 'C:\Users\leolo\.codex\skills\soh-runtime-playtest\scripts\invoke-input-sequence.ps1' 'Executor de input'
$inputProfile = Resolve-ExistingFile 'C:\Users\leolo\.codex\skills\soh-runtime-playtest\references\oot-keyboard-profile.json' 'Perfil de input'

Assert-ChildPath $mods $runtime 'Diretorio de mods'
Assert-ChildPath $cache $mods 'Cache temporario de mods'
Assert-ChildPath $disabledMods $mods 'Marcador de protecao de boot'
Assert-ChildPath $save $runtime 'Save'
Assert-ChildPath $config $runtime 'Configuracao'
[System.IO.Directory]::CreateDirectory($mods) | Out-Null
[System.IO.Directory]::CreateDirectory($evidence) | Out-Null

# SetForegroundWindow retorna zero quando a janela ja esta em primeiro plano em
# algumas versoes do Windows. A copia local mantem o assert final de foco, mas
# so trata zero como erro quando ainda seria necessario trocar de janela.
$input = Join-Path $evidence 'invoke-input-sequence.focus-safe.ps1'
$inputText = Get-Content -LiteralPath $inputSource -Raw
$focusOriginal = @'
Assert-TargetProcess
if (-not [RuntimeInput.NativeMethods]::SetForegroundWindow($process.MainWindowHandle)) {
    throw "Windows recusou foco para a janela do PID $ProcessId."
}
Start-Sleep -Milliseconds 150
Assert-TargetProcess -RequireFocus
'@
$focusReplacement = @'
Assert-TargetProcess
if ([RuntimeInput.NativeMethods]::GetForegroundWindow() -ne $process.MainWindowHandle) {
    $focused = [RuntimeInput.NativeMethods]::SetForegroundWindow($process.MainWindowHandle)
    if (-not $focused -and [RuntimeInput.NativeMethods]::GetForegroundWindow() -ne $process.MainWindowHandle) {
        [RuntimeInput.NativeMethods]::keybd_event([byte]0x12, [byte]0, 0, [UIntPtr]::Zero)
        try {
            $focused = [RuntimeInput.NativeMethods]::SetForegroundWindow($process.MainWindowHandle)
        } finally {
            [RuntimeInput.NativeMethods]::keybd_event([byte]0x12, [byte]0, 2, [UIntPtr]::Zero)
        }
    }
    if (-not $focused -and [RuntimeInput.NativeMethods]::GetForegroundWindow() -ne $process.MainWindowHandle) {
        throw "Windows recusou foco para a janela do PID $ProcessId."
    }
}
Start-Sleep -Milliseconds 150
Assert-TargetProcess -RequireFocus
'@
if (-not $inputText.Contains($focusOriginal)) {
    throw 'Contrato de foco do executor de input mudou; revise a copia local'
}
[System.IO.File]::WriteAllText($input, $inputText.Replace($focusOriginal, $focusReplacement),
    [System.Text.UTF8Encoding]::new($false))

$safeSession = $SessionId -replace '[^A-Za-z0-9._-]', '_'
$saveBackup = Join-Path $evidence "$safeSession.file1.sav.before"
$configBackup = Join-Path $evidence "$safeSession.shipofharkinian.json.before"
$sequencePaths = @(
    (Join-Path $evidence "$safeSession.open-file.sequence.json"),
    (Join-Path $evidence "$safeSession.scene-menu.sequence.json"),
    (Join-Path $evidence "$safeSession.select-field.sequence.json"),
    (Join-Path $evidence "$safeSession.launch-field.sequence.json")
)
$inputResults = @(
    (Join-Path $evidence "$safeSession.open-file.input.json"),
    (Join-Path $evidence "$safeSession.scene-menu.input.json"),
    (Join-Path $evidence "$safeSession.select-field.input.json"),
    (Join-Path $evidence "$safeSession.launch-field.input.json")
)
$confirmationCapture = Join-Path $evidence "$safeSession.file-confirmation.png"
$selectionCapture = Join-Path $evidence "$safeSession.field-selected.png"
$capture = Join-Path $evidence "$safeSession.hyrule-field.png"
$summaryPath = Join-Path $evidence "$safeSession.summary.json"
$manifestPath = Join-Path $evidence "runtime-session-$safeSession.json"

$reservedPaths = @($saveBackup, $configBackup) + $sequencePaths + $inputResults + @(
    $confirmationCapture, $selectionCapture, $capture, $summaryPath, $manifestPath,
    (Join-Path $evidence "runtime-session-$safeSession.result.json")
)
foreach ($reserved in $reservedPaths) {
    if (Test-Path -LiteralPath $reserved) {
        throw "Evidencia da sessao ja existe: $reserved"
    }
}

$resolvedPackages = @($Packages | ForEach-Object { Resolve-ExistingFile $_ 'Pacote' })
if (Test-Path -LiteralPath $cache) {
    Remove-Item -LiteralPath $cache -Recurse -Force
}
if (Test-Path -LiteralPath $disabledMods) {
    Remove-Item -LiteralPath $disabledMods -Force
}
foreach ($existing in @(Get-ChildItem -LiteralPath $mods -File -ErrorAction Stop |
        Where-Object { $_.Extension -in '.shipmod', '.zip' })) {
    Assert-ChildPath $existing.FullName $mods 'Pacote anterior'
    Remove-Item -LiteralPath $existing.FullName -Force
}
foreach ($package in $resolvedPackages) {
    Copy-Item -LiteralPath $package -Destination (Join-Path $mods ([System.IO.Path]::GetFileName($package)))
}
$stagedPackages = @($resolvedPackages | ForEach-Object { Join-Path $mods ([System.IO.Path]::GetFileName($_)) })

Copy-Item -LiteralPath $save -Destination $saveBackup
Copy-Item -LiteralPath $config -Destination $configBackup

$openSequence = @(
    [ordered]@{ action = 'wait'; ms = 8000 },
    [ordered]@{ action = 'press'; key = 'game_a'; ms = 180 },
    [ordered]@{ action = 'wait'; ms = 3000 },
    [ordered]@{ action = 'press'; key = 'game_a'; ms = 180 },
    [ordered]@{ action = 'wait'; ms = 2500 },
    [ordered]@{ action = 'press'; key = 'game_a'; ms = 180 },
    [ordered]@{ action = 'wait'; ms = 7000 },
    [ordered]@{ action = 'capture'; path = $confirmationCapture.Replace('\', '/') },
    [ordered]@{ action = 'release_all' }
)
$menuSequence = @(
    [ordered]@{ action = 'press'; key = 'game_a'; ms = 180 },
    [ordered]@{ action = 'wait'; ms = 15000 },
    [ordered]@{ action = 'release_all' }
)
$selectSequence = [System.Collections.Generic.List[object]]::new()
for ($i = 0; $i -lt 14; ++$i) {
    $selectSequence.Add([ordered]@{ action = 'press'; key = 'UP'; ms = 120 })
    $selectSequence.Add([ordered]@{ action = 'wait'; ms = 160 })
}
$selectSequence.Add([ordered]@{ action = 'wait'; ms = 1000 })
$selectSequence.Add([ordered]@{ action = 'capture'; path = $selectionCapture.Replace('\', '/') })
$selectSequence.Add([ordered]@{ action = 'release_all' })
$launchSequence = @(
    [ordered]@{ action = 'press'; key = 'game_a'; ms = 180 },
    [ordered]@{ action = 'wait'; ms = 15000 }
)
$launchList = [System.Collections.Generic.List[object]]::new()
foreach ($step in $launchSequence) { $launchList.Add($step) }
for ($i = 0; $i -lt 8; ++$i) {
    $launchList.Add([ordered]@{ action = 'press'; key = 'game_a'; ms = 180 })
    $launchList.Add([ordered]@{ action = 'wait'; ms = 1500 })
}
$launchList.Add([ordered]@{ action = 'wait'; ms = 15000 })
$launchList.Add([ordered]@{ action = 'capture'; path = $capture.Replace('\', '/') })
$launchList.Add([ordered]@{ action = 'wait'; ms = 5000 })
$launchList.Add([ordered]@{ action = 'release_all' })
$sequences = [object[]]::new(4)
$sequences[0] = [object[]]$openSequence
$sequences[1] = [object[]]$menuSequence
$sequences[2] = [object[]]@($selectSequence)
$sequences[3] = [object[]]@($launchList)
for ($i = 0; $i -lt $sequencePaths.Count; ++$i) {
    [System.IO.File]::WriteAllText($sequencePaths[$i], ($sequences[$i] | ConvertTo-Json -Depth 5) + [Environment]::NewLine,
        [System.Text.UTF8Encoding]::new($false))
}

$tracked = @(
    (Join-Path $runtime 'oot.o2r'),
    (Join-Path $runtime 'mm.o2r'),
    (Join-Path $runtime 'soh.o2r'),
    $stagedPackages,
    $save,
    $config
)
& $prepare -ExePath $exe -LogPath $log -ArchiveDirectory $evidence -BootstrapFile $bootstrap `
    -ExpectedBootstrapMarkers @('ShipLua inicializando', 'ShipLua inicializado') `
    -ExpectedSha256 $ExpectedExeSha256 -TrackPaths $tracked -SessionId $safeSession -Json | Out-Null

$process = $null
$runtimeError = $null
try {
    $process = Start-Process -FilePath $exe -WorkingDirectory $runtime -PassThru
    for ($attempt = 0; $attempt -lt 40; ++$attempt) {
        Start-Sleep -Milliseconds 250
        $process.Refresh()
        if ($process.HasExited) {
            throw "Runtime encerrou antes de criar a janela (exit=$($process.ExitCode))"
        }
        if ($process.MainWindowHandle -ne 0) {
            break
        }
    }
    if ($process.MainWindowHandle -eq 0) {
        throw 'Runtime nao criou janela em 10 segundos'
    }
    Start-Sleep -Milliseconds 750
    $shell = New-Object -ComObject WScript.Shell
    for ($i = 0; $i -lt $sequencePaths.Count; ++$i) {
        if (-not $shell.AppActivate($process.Id)) {
            throw "Windows recusou ativar a janela do PID $($process.Id)"
        }
        Start-Sleep -Milliseconds 300
        & $input -ProcessId $process.Id -ExpectedExePath $exe -SequencePath $sequencePaths[$i] `
            -InputProfilePath $inputProfile -ResultPath $inputResults[$i] -Execute -Json | Out-Null
    }
} catch {
    $runtimeError = $_
} finally {
    if ($process) {
        $live = Get-Process -Id $process.Id -ErrorAction SilentlyContinue
        if ($live) {
            $actual = [System.IO.Path]::GetFullPath($live.Path)
            if ($actual -ne $exe) {
                throw "Recusa encerrar PID $($process.Id): $actual != $exe"
            }
            Stop-Process -Id $process.Id
            Wait-Process -Id $process.Id -ErrorAction SilentlyContinue
        }
    }
    Copy-Item -LiteralPath $saveBackup -Destination $save -Force
    Copy-Item -LiteralPath $configBackup -Destination $config -Force
}

if ($runtimeError) {
    throw $runtimeError
}

$logText = Get-Content -LiteralPath $log -Raw
$issues = [System.Collections.Generic.List[string]]::new()
foreach ($id in $ExpectedModIds) {
    if ($logText.IndexOf("ShipLua [$id]: loaded mod", [System.StringComparison]::OrdinalIgnoreCase) -lt 0) {
        $issues.Add("Mod nao carregado: $id")
    }
}
$expectedCount = $ExpectedModIds.Count
if ($logText -notmatch "ShipLua carregou $expectedCount mod\(s\)") {
    $issues.Add("Contagem esperada de mods ausente: $expectedCount")
}
if ($ExpectedModIds -contains 'linkspan.hyrule_field_dynamic_vegetation') {
    if ($logText -notmatch 'grass-v:.*gameplay=1.*scene=81.*active=1.*spawned=1') {
        $issues.Add('GRASS nao ficou ativa em Hyrule Field')
    }
    if ($logText -notmatch 'grass-v:.*full_rebuilds=0.*draw_per_plant=0.*render_fail=0') {
        $issues.Add('Invariantes runtime da GRASS ausentes')
    }
}
if ($logText -match 'access violation|provider rejeitado|native provider.+failed|fatal error') {
    $issues.Add('Log contem marcador de falha fatal/provider')
}

$resultJson = & $finish -ManifestPath $manifestPath -RequireTrackedUnchanged -Strict -Json
$finishResult = $resultJson | ConvertFrom-Json
$summary = [ordered]@{
    session = $safeSession
    packages = @($resolvedPackages | ForEach-Object {
        [ordered]@{ path = $_; sha256 = (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash }
    })
    expected_mod_ids = @($ExpectedModIds)
    screenshot = $capture
    log = $finishResult.archivedPostLog
    runtime_session_valid = [bool]$finishResult.valid
    issues = @($issues)
    valid = [bool]($finishResult.valid -and $issues.Count -eq 0)
}
[System.IO.File]::WriteAllText($summaryPath, ($summary | ConvertTo-Json -Depth 6) + [Environment]::NewLine,
    [System.Text.UTF8Encoding]::new($false))

$summary | ConvertTo-Json -Depth 6
if (-not $summary.valid) {
    exit 3
}
