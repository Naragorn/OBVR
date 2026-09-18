# Real-engine replay run. Uses a COPY of a save and restores both INIs byte-for-byte.
[CmdletBinding()]
param(
    [string]$GameDir = 'D:\SteamLibrary\steamapps\common\Oblivion',
    [Parameter(Mandatory=$true)][string]$Fixture,
    [string]$SteamExe = 'C:\Steam\steam.exe',
    [switch]$DirectLaunch,
    [switch]$OBSELoader,
    [switch]$SteamLaunch,
    [switch]$DisableReplay,
    [switch]$MenuOnboarding,
    [switch]$WaterOnly,
    [switch]$WaterDiagnostic,
    [switch]$Visible,
    [Nullable[int]]$WaterReflectionMode = $null,
    [int]$TimeoutSeconds = 360,
    [string]$Python = 'C:\Users\Nadi\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
)
$ErrorActionPreference = 'Stop'
if (Get-Process Oblivion -ErrorAction SilentlyContinue) { throw 'A live Oblivion session exists.' }
if ($TimeoutSeconds -lt 10) { throw 'Timeout must be at least 10 seconds.' }
if (([int]$DirectLaunch.IsPresent + [int]$OBSELoader.IsPresent + [int]$SteamLaunch.IsPresent) -gt 1) { throw 'Choose one launch route.' }
if (-not $DirectLaunch -and -not $SteamLaunch) { $OBSELoader = [switch]::new($true) }
# WaterOnly must reach the main-menu load command without a physical menu click.
# The startup replay supplies the synthetic HMD/controller pose used by the
# existing real-engine menu path; after the load it is disabled normally.
if ($WaterOnly) { $MenuOnboarding = [switch]::new($true) }
if (-not (Test-Path -LiteralPath $Fixture -PathType Leaf) -or [IO.Path]::GetExtension($Fixture) -ne '.ess') {
    throw 'Fixture must be an existing .ess save.'
}
$repo = Split-Path $PSScriptRoot -Parent
$runId = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$runDir = Join-Path $repo "build-ci\vr-tests\$runId"
$documents = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Oblivion'
$gameIni = Join-Path $documents 'Oblivion.ini'
$modIni = Join-Path $GameDir 'Data\OBSE\Plugins\OBVR.ini'
$logPath = Join-Path $GameDir 'OBVR.log'
$saveDir = Join-Path $documents "OBVR-Test-$runId"
$originalGame = [IO.File]::ReadAllBytes($gameIni)
$originalMod = [IO.File]::ReadAllBytes($modIni)
New-Item -ItemType Directory -Path $runDir | Out-Null
[IO.File]::WriteAllBytes((Join-Path $runDir 'Oblivion.ini.original'), $originalGame)
[IO.File]::WriteAllBytes((Join-Path $runDir 'OBVR.ini.original'), $originalMod)
function Set-IniValue([string]$Text, [string]$Section, [string]$Key, [string]$Value) {
    $sectionPattern = '(?ims)^\[' + [regex]::Escape($Section) + '\][^\r\n]*\r?\n(?:(?!^\[).)*'
    $match = [regex]::Match($Text, $sectionPattern)
    if (-not $match.Success) { return $Text + "`r`n[$Section]`r`n$Key=$Value`r`n" }
    $block = $match.Value
    $keyPattern = '(?im)^' + [regex]::Escape($Key) + '\s*=[^\r\n]*'
    if ([regex]::IsMatch($block, $keyPattern)) {
        $block = [regex]::Replace($block, $keyPattern, [System.Text.RegularExpressions.MatchEvaluator]{param($m) "$Key=$Value"})
    } else { $block += "$Key=$Value`r`n" }
    return $Text.Substring(0, $match.Index) + $block + $Text.Substring($match.Index + $match.Length)
}
function Set-OptionalWaterReflectionMode([string]$Text, [Nullable[int]]$Mode) {
    if ($null -eq $Mode) { return $Text }
    if ($Mode -lt 0 -or $Mode -gt 3) {
        throw 'WaterReflectionMode must be 0 (vanilla), 1 (static colour), or 2 (cyclopean capture), or 3 (experimental reprojection).'
    }
    return Set-IniValue $Text 'Render' 'WaterReflectionMode' ([string]$Mode)
}
function Get-TrackedOblivionPids([string]$Text) {
    $ids = [System.Collections.Generic.List[int]]::new()
    if ([string]::IsNullOrEmpty($Text)) { return $ids.ToArray() }
    $pattern = '(?im)^\[[^\]]+\]\s+AppID\s+22330\s+adding\s+PID\s+(\d+)\s+as\s+a\s+tracked\s+process\s+.*?Oblivion\.exe'
    foreach ($match in [regex]::Matches($Text, $pattern)) {
        $ids.Add([int]$match.Groups[1].Value)
    }
    return $ids.ToArray()
}
$owned = $null
$ownedProcesses = [System.Collections.Generic.List[object]]::new()
$ownedPids = @{}
$loader = $null
$reason = 'not started'
$windowStyle = if ($Visible) { 'Normal' } else { 'Hidden' }
$startedAt = [DateTime]::UtcNow
$steamLog = Join-Path (Split-Path $SteamExe -Parent) 'logs\gameprocess_log.txt'
$steamLogLength = if (Test-Path -LiteralPath $steamLog) { (Get-Content -LiteralPath $steamLog -Raw).Length } else { 0 }
try {
    New-Item -ItemType Directory -Path $saveDir | Out-Null
    Copy-Item -LiteralPath $Fixture -Destination (Join-Path $saveDir 'OBVR_TestFixture.ess')
    $cosave = [IO.Path]::ChangeExtension($Fixture, '.obse')
    if (Test-Path -LiteralPath $cosave) { Copy-Item -LiteralPath $cosave -Destination (Join-Path $saveDir 'OBVR_TestFixture.obse') }
    # Preserve the original encoding bytes on restore; these temporary copies use the game's ANSI INI encoding.
    $encoding = [Text.Encoding]::Default
    $text = $encoding.GetString($originalGame)
    $text = Set-IniValue $text 'General' 'SLocalSavePath' "OBVR-Test-$runId\"
    [IO.File]::WriteAllText($gameIni, $text, $encoding)
    $text = $encoding.GetString($originalMod)
    foreach ($setting in @(
        @('Debug','VRTestSuite','1'), @('Debug','VRTestWaterOnly',$(if($WaterOnly){'1'}else{'0'})), @('Debug','VRTestWaterCoverageDiagnostic',$(if($WaterDiagnostic){'1'}else{'0'})), @('Debug','ReloadEveryFrames','0'),
        @('Debug','FirstPersonTreeProbe','1'),
        @('Hands','Enabled',$(if($MenuOnboarding){'0'}else{'1'})), @('Hands','PinHands','1'), @('Hands','WristMenu','1'), @('Hands','WristHud','1'), @('Hands','WristMenuWidth','0.7'), @('Hands','WristHudWidth','0.35'), @('Render','HudAnchor','world'), @('Hands','ControllerMenus','0'), @('Onboarding','NativePrototype','1'),
        @('Render','Enabled','1'), @('Render','Stereo','dual'),
        @('Onboarding','ShowAtStart',$(if($MenuOnboarding){'1'}else{'0'})))) {
        $text = Set-IniValue $text $setting[0] $setting[1] $setting[2]
    }
    $text = Set-OptionalWaterReflectionMode $text $WaterReflectionMode
    if ($DisableReplay) { $text = Set-IniValue $text 'Debug' 'VRTestSuite' '0' }
    [IO.File]::WriteAllText($modIni, $text, $encoding)
    Copy-Item -LiteralPath $gameIni -Destination (Join-Path $runDir 'Oblivion.ini.test')
    Copy-Item -LiteralPath $modIni -Destination (Join-Path $runDir 'OBVR.ini.test')
    $startedAt = [DateTime]::UtcNow
    $startupGraceUntil = $startedAt.AddSeconds([Math]::Min(60.0, [double]$TimeoutSeconds))
    if ($OBSELoader) {
        $loader = Start-Process -FilePath (Join-Path $GameDir 'obse_loader.exe') -WorkingDirectory $GameDir -WindowStyle $windowStyle -PassThru
    } elseif ($DirectLaunch) {
        $owned = Start-Process -FilePath (Join-Path $GameDir 'Oblivion.exe') -WorkingDirectory $GameDir -WindowStyle $windowStyle -PassThru
        $ownedProcesses.Add($owned); $ownedPids[[int]$owned.Id] = $true
    } else {
        # Valve's -applaunch route supplies Steam's launch context. The forwarding
        # Steam process is NOT the game and must never be treated as owned.
        Start-Process -FilePath $SteamExe -ArgumentList @('-applaunch','22330') -WindowStyle $windowStyle | Out-Null
    }
    $reason = 'timeout'
    Write-Host "VR suite artifacts=$runDir"
    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    while ([DateTime]::UtcNow -lt $deadline) {
        Start-Sleep -Seconds 2
        if ($OBSELoader -and (-not $owned -or $owned.HasExited)) {
            $children = @(Get-CimInstance Win32_Process -Filter "Name='Oblivion.exe'" | Where-Object {
                $_.ParentProcessId -eq $loader.Id -and $_.ExecutablePath -eq (Join-Path $GameDir 'Oblivion.exe')
            })
            if ($children.Count -gt 1) { throw 'Ambiguous loader children.' }
            if ($children.Count -eq 1) {
                $candidate=Get-Process -Id $children[0].ProcessId -ErrorAction Stop
                if ($candidate.StartTime.ToUniversalTime() -ge $startedAt -and -not $ownedPids.ContainsKey([int]$candidate.Id)) {
                    $ownedPids[[int]$candidate.Id] = $true
                    $ownedProcesses.Add($candidate)
                    $owned=$candidate; Write-Host "Owned OBSE child PID=$($owned.Id)"
                }
            }
        }
        # OBSE can hand off to Steam: the loader child may exit before Steam
        # creates the real game process. Steam's tracked-PID record is the
        # ownership evidence for that replacement process.
        if (-not $DirectLaunch -and (Test-Path -LiteralPath $steamLog)) {
            $steamText = Get-Content -LiteralPath $steamLog -Raw
            if ($steamText.Length -lt $steamLogLength) { $steamLogLength = 0 }
            if ($steamText.Length -ge $steamLogLength) {
                $newSteamText = $steamText.Substring($steamLogLength)
                foreach ($trackedPid in @(Get-TrackedOblivionPids $newSteamText)) {
                    if ($ownedPids.ContainsKey([int]$trackedPid)) { continue }
                    try { $candidate=Get-Process -Id $trackedPid -ErrorAction Stop } catch { continue }
                    if ($candidate.StartTime.ToUniversalTime() -ge $startedAt -and
                        $candidate.Path -eq (Join-Path $GameDir 'Oblivion.exe')) {
                        $ownedPids[[int]$candidate.Id] = $true
                        $ownedProcesses.Add($candidate)
                        $owned=$candidate; Write-Host "Owned Steam game PID=$($owned.Id)"
                    }
                }
            }
        }
        if (Test-Path -LiteralPath $logPath) {
            $info = Get-Item -LiteralPath $logPath
            if ($info.LastWriteTimeUtc -ge $startedAt) {
                $log = Get-Content -LiteralPath $logPath -Raw
                if ($log -match 'VRTEST finished status=') { $reason = 'finished'; break }
                if ($log -match 'VRTEST blocked') { $reason = 'interfaces blocked'; break }
            }
        }
        if ($owned -and $owned.HasExited) {
            $exitCode = $owned.ExitCode
            $live = @($ownedProcesses | Where-Object { -not $_.HasExited })
            if ($live.Count -gt 0) { $owned = $live[$live.Count - 1] }
            elseif ([DateTime]::UtcNow -ge $startupGraceUntil) {
                $reason = "process exited: $exitCode"; break
            }
        }
    }
} catch {
    $reason = $_.Exception.Message
} finally {
    # Only stop the Process object created by this run; never kill by image name.
    try {
        foreach ($process in $ownedProcesses) { if ($process -and -not $process.HasExited) { $process.Kill(); $process.WaitForExit() } }
        if ($loader -and -not $loader.HasExited) { $loader.Kill(); $loader.WaitForExit() }
    } finally {
        try { [IO.File]::WriteAllBytes($gameIni, $originalGame) }
        finally { [IO.File]::WriteAllBytes($modIni, $originalMod) }
    }
    if ((Test-Path -LiteralPath $logPath) -and (Get-Item -LiteralPath $logPath).LastWriteTimeUtc -ge $startedAt) {
        Copy-Item -LiteralPath $logPath -Destination (Join-Path $runDir 'OBVR.log')
    } else { [IO.File]::WriteAllText((Join-Path $runDir 'OBVR.log'), '') }
    Get-ChildItem -LiteralPath $GameDir -Filter 'OBVR-VRTest-*.bmp' | Where-Object LastWriteTimeUtc -ge $startedAt |
        Copy-Item -Destination $runDir
    # Preserve screenshots made during the same controlled run for the water pixel oracle.
    Get-ChildItem -LiteralPath $GameDir -Filter 'ScreenShot*.bmp' | Where-Object LastWriteTimeUtc -ge $startedAt |
        Copy-Item -Destination $runDir
    Get-ChildItem -LiteralPath $GameDir -Filter 'OBVR-Water*.bin' | Where-Object LastWriteTimeUtc -ge $startedAt |
        Copy-Item -Destination $runDir
    foreach ($name in @('obse.log','obse_loader.log','obse_steam_loader.log','Oblivion_d3d9.log','OBSECrashDump.dmp')) {
        $path = Join-Path $GameDir $name
        if ((Test-Path -LiteralPath $path) -and (Get-Item -LiteralPath $path).LastWriteTimeUtc -ge $startedAt) {
            Copy-Item -LiteralPath $path -Destination $runDir
        }
    }
    @{ reason=$reason; pid=if($owned){$owned.Id}else{$null}; fixture=$Fixture; isolatedSaves=$saveDir;
       gameConfigRestored=([Convert]::ToBase64String([IO.File]::ReadAllBytes($gameIni)) -eq [Convert]::ToBase64String($originalGame));
       modConfigRestored=([Convert]::ToBase64String([IO.File]::ReadAllBytes($modIni)) -eq [Convert]::ToBase64String($originalMod)) } |
        ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runDir 'runner.json') -Encoding UTF8
}
& $Python (Join-Path $PSScriptRoot 'vr_test_report.py') $runDir
exit $LASTEXITCODE


