param(
 [string]$GameDir = 'D:\SteamLibrary\steamapps\common\Oblivion',
 [string]$MenuQuePlugins = 'D:\Modding\Oblivion - A Painted World\mods\MenuQue - OBSE Plugin\OBSE\Plugins'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if (Get-Process Oblivion -ErrorAction SilentlyContinue) { throw 'Close Oblivion before installing the prototype.' }
$plugins=Join-Path $GameDir 'Data\OBSE\Plugins'
$dll=Join-Path $root 'build-ci\Release\OBVR.dll'
$assetNames=@('Generic\OBVR_Onboarding.xml','Generic\OBVR_Settings.xml','Prefabs\OBVR\button_highlight.xml')
foreach ($name in $assetNames) {
 if (!(Test-Path -LiteralPath (Join-Path $root ('assets\menus\'+$name)) -PathType Leaf)) { throw "Missing XML: $name" }
}
foreach ($file in @($dll,(Join-Path $plugins 'OBVR.ini'),(Join-Path $MenuQuePlugins 'MenuQue\Submodule.Game.dll'))) {
 if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing: $file" }
}
$expected='B1F904137A1CDF888F1E4A2F24BD293CB17DD9EFFB1502021256C25FD5CFBC91'
if ((Get-FileHash -LiteralPath (Join-Path $MenuQuePlugins 'MenuQue\Submodule.Game.dll')).Hash -ne $expected) {
 throw 'This prototype was verified against a different MenuQue binary.'
}
$backup=Join-Path $root ('build-ci\native-menu-backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $backup | Out-Null
$targets=@('OBVR_Input\actions.json','OBVR_Input\knuckles.json','OBVR_Input\oculus_touch.json','OBVR.dll','OBVR.ini','MenuQue.dll','MenuQue\Submodule.Game.dll','MenuQue\Settings.ini')
foreach ($name in $targets) {
 $existing=Join-Path $plugins $name
 if (Test-Path -LiteralPath $existing) {
  $destination=Join-Path $backup $name
  New-Item -ItemType Directory -Force (Split-Path -Parent $destination) | Out-Null
  Copy-Item -LiteralPath $existing -Destination $destination
 }
}
foreach ($name in $assetNames) {
 $destination=Join-Path $GameDir ('Data\Menus\'+$name)
 if (Test-Path -LiteralPath $destination) {
  $old=Join-Path $backup ('Menus\'+$name)
  New-Item -ItemType Directory -Force (Split-Path -Parent $old) | Out-Null
  Copy-Item -LiteralPath $destination -Destination $old
 }
 New-Item -ItemType Directory -Force (Split-Path -Parent $destination) | Out-Null
 Copy-Item -LiteralPath (Join-Path $root ('assets\menus\'+$name)) -Destination $destination
}
Copy-Item -LiteralPath $dll -Destination (Join-Path $plugins 'OBVR.dll')
$inputDir=Join-Path $plugins 'OBVR_Input'
New-Item -ItemType Directory -Force $inputDir | Out-Null
Get-ChildItem -LiteralPath (Join-Path $root 'assets\input') -File | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $inputDir $_.Name) }
# MenuQue is taken from the user's existing installation, never redistributed.
New-Item -ItemType Directory -Force (Join-Path $plugins 'MenuQue') | Out-Null
foreach ($name in @('MenuQue.dll','MenuQue\Submodule.Game.dll','MenuQue\Settings.ini')) {
 if (!(Test-Path -LiteralPath (Join-Path $plugins $name))) {
  Copy-Item -LiteralPath (Join-Path $MenuQuePlugins $name) -Destination (Join-Path $plugins $name)
 }
}
Add-Type -TypeDefinition @'
using System.Runtime.InteropServices;
public static class NativeMenuIni {
 [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
 public static extern bool WritePrivateProfileString(string section,string key,string value,string file);
}
'@
foreach ($key in @('NativePrototype')) {
 if (![NativeMenuIni]::WritePrivateProfileString('Onboarding',$key,'1',(Join-Path $plugins 'OBVR.ini'))) { throw "Could not write $key" }
}
Write-Output "Native menus installed. Original files: $backup"
