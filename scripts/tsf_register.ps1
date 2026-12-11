# SPDX-License-Identifier: GPL-2.0-or-later
# Registers the TSF preview from %ProgramFiles%\VietKeyboard, never from build\.
# Every process that uses the text service loads this DLL, elevated ones included,
# so the registered path must be writable only by administrators.
param([Parameter(Mandatory = $true)][ValidateSet('install', 'uninstall')][string]$Action)
$ErrorActionPreference = 'Stop'

$principal = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Error 'Run this script elevated (the .cmd launcher shows the UAC prompt).'
    exit 1
}

$regsvr = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$destDir = Join-Path $env:ProgramFiles 'VietKeyboard'
$dest = Join-Path $destDir 'VietKeyboard.TSF.dll'
$source = Join-Path (Split-Path -Parent $PSScriptRoot) 'build\VietKeyboard.TSF.dll'

function Invoke-Regsvr([string[]]$arguments) {
    $quoted = $arguments | ForEach-Object { if ($_ -like '/*') { $_ } else { '"' + $_ + '"' } }
    $process = Start-Process -FilePath $regsvr -ArgumentList $quoted -Wait -PassThru
    return $process.ExitCode
}

if ($Action -eq 'install') {
    if (-not (Test-Path -LiteralPath $source)) { Write-Error "Missing $source. Build TSF first."; exit 1 }
    # An older version registered the DLL straight from build\. Drop that registration first.
    Invoke-Regsvr @('/u', '/s', $source) | Out-Null
    New-Item -ItemType Directory -Force -Path $destDir | Out-Null
    try { Copy-Item -LiteralPath $source -Destination $dest -Force }
    catch { Write-Error 'The installed DLL is in use. Sign out of Windows, sign back in, then run this again.'; exit 2 }
    exit (Invoke-Regsvr @($dest))
}

$result = 0
if (Test-Path -LiteralPath $dest) { $result = Invoke-Regsvr @('/u', $dest) }
if (Test-Path -LiteralPath $source) { Invoke-Regsvr @('/u', '/s', $source) | Out-Null }
exit $result
