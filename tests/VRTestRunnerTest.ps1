$ErrorActionPreference = 'Stop'
$tokens=$null; $errors=$null
$ast=[Management.Automation.Language.Parser]::ParseFile((Join-Path $PSScriptRoot '../tools/vr-test-run.ps1'),[ref]$tokens,[ref]$errors)
if ($errors.Count) { throw ($errors | Out-String) }
$function=$ast.Find({param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Set-IniValue'},$true)
Invoke-Expression $function.Extent.Text
$modeFunction=$ast.Find({param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Set-OptionalWaterReflectionMode'},$true)
Invoke-Expression $modeFunction.Extent.Text
$trackedFunction=$ast.Find({param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Get-TrackedOblivionPids'},$true)
Invoke-Expression $trackedFunction.Extent.Text
$steamSample="[2026-09-17 12:17:29] AppID 22330 adding PID 43240 as a tracked process ``""D:\SteamLibrary\steamapps\common\Oblivion\Oblivion.exe``"" `r`n[2026-09-17 12:17:29] AppID 22330 adding PID 43241 as a tracked process ``""D:\SteamLibrary\steamapps\common\Oblivion\OblivionLauncher.exe``"""
$tracked=@(Get-TrackedOblivionPids $steamSample)
if($tracked.Count -ne 1 -or $tracked[0] -ne 43240){throw 'delayed Steam game PID parsing failed'}
$source="[General]`r`nSLocalSavePath=Saves\`r`nKeep=1`r`n[Other]`r`nSLocalSavePath=untouched`r`n"
$result=Set-IniValue $source 'General' 'SLocalSavePath' 'Test\'
if ($result -cne $source.Replace('SLocalSavePath=Saves\','SLocalSavePath=Test\')) { throw 'section isolation failed' }
$result=Set-IniValue '[Other]' 'New' 'Key' 'value'
if ($result -notmatch '\[New\]\r\nKey=value') { throw 'missing section failed' }
$result=Set-IniValue "[New]`nKeep=1`n[Other]`nKey=old" 'New' 'Key' 'value'
if ($result -notmatch 'Keep=1\nKey=value\r\n\[Other\]\nKey=old') { throw 'missing key failed' }
$result=Set-IniValue "[new]`nKEY=old`nKEY=duplicate`n" 'New' 'Key' '$literal'
if ($result -cne "[new]`nKey=`$literal`nKey=`$literal`n") { throw 'case/duplicates/literal replacement failed' }
$source="[Render]`r`nWaterReflectionMode=2`r`n"
if ((Set-OptionalWaterReflectionMode $source $null) -cne $source) { throw 'unspecified water mode must preserve the INI' }
foreach ($mode in 0..3) {
    $result=Set-OptionalWaterReflectionMode $source $mode
    if ($result -notmatch "WaterReflectionMode=$mode") { throw "water mode $mode was not applied" }
}
$invalidRejected=$false
try { Set-OptionalWaterReflectionMode $source 4 | Out-Null } catch { $invalidRejected=$true }
if (-not $invalidRejected) { throw 'invalid water mode was not rejected' }
$runnerText = Get-Content (Join-Path $PSScriptRoot '../tools/vr-test-run.ps1') -Raw
if ($runnerText -notmatch '\$windowStyle = if \(\$Visible\)') { throw 'visible launch style switch missing' }
if ($runnerText -match '-WindowStyle Hidden') { throw 'launch path ignored the visible switch' }
if ($runnerText -notmatch "Filter 'ScreenShot\*\.bmp'") { throw 'runner does not preserve screenshot evidence' }
if ($runnerText -notmatch '\$trackedPid') { throw 'Steam handoff must use a non-reserved PID variable' }
if ($runnerText -match 'foreach \(\$pid in') { throw 'Steam handoff must not assign PowerShell automatic $PID' }
if ($runnerText -notmatch '\$WaterOnly\) \{ \$MenuOnboarding') { throw 'WaterOnly must enable the startup replay menu path' }
Write-Host 'Runner syntax and INI flows passed'

