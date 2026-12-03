<#
.SYNOPSIS
  Flash da Windows con esptool usando flash_args della build fatta in WSL.
.EXAMPLE
  tools/flash.ps1 -Project firmware/bringup
  tools/flash.ps1 -Project firmware/bringup -Port COM56 -NoReset
.NOTES
  -NoReset: non usa il reset automatico (--before no-reset; --after resta -After, default hard-reset);
            la board va messa in download mode a mano (BOOT + RST).
#>
[CmdletBinding(PositionalBinding=$false)]
param(
    [Parameter(Mandatory = $true)][string]$Project,
    [string]$Port,
    [int]$Baud = 460800,
    [switch]$NoReset,
    [string]$After = 'hard-reset',   # verificato (T3): col firmware IDF su USB CDC hard-reset (RTS) riavvia l'app; PID 0002 e' lo stesso di ROM e app, quindi il PID non dice in che stato e' la board
    [string]$Distro = 'Ubuntu',
    [string]$WslUser
)

$ErrorActionPreference = 'Stop'

if (-not $WslUser) { $WslUser = (& wsl.exe -d $Distro -- bash -c 'echo -n $USER').Trim() }
$name = Split-Path -Leaf ([System.IO.Path]::GetFullPath($(if ([System.IO.Path]::IsPathRooted($Project)) { $Project } else { Join-Path (Split-Path -Parent $PSScriptRoot) $Project })))
$buildDir = "\\wsl.localhost\$Distro\home\$WslUser\build\$name"
if (-not (Test-Path (Join-Path $buildDir 'flash_args'))) {
    throw "flash_args non trovato in $buildDir. Esegui prima: tools/idf.ps1 -Project $Project build"
}

if (-not $Port) {
    $ErrorActionPreference = 'Continue'   # python scrive "N ports found" su stderr
    $out = & python -m serial.tools.list_ports -v 2>&1 | ForEach-Object { "$_" }
    $ErrorActionPreference = 'Stop'
    $cur = $null
    foreach ($l in $out) {
        if ($l -match '^(COM\d+)\s*$') { $cur = $Matches[1] }
        elseif ($cur -and $l -match 'VID:PID=303A:') { $Port = $cur; break }
    }
    if (-not $Port) { throw 'Nessuna porta con VID 303A trovata. Usa -Port o metti la board in download mode.' }
    Write-Host "Porta rilevata: $Port"
}

$esp = @('-m', 'esptool', '--chip', 'esp32s2', '-p', $Port, '-b', $Baud, '--after', $After)
if ($NoReset) { $esp += @('--before', 'no-reset') }   # --after resta quello scelto
$esp += @('write-flash', '@flash_args')

Push-Location $buildDir
try {
    & python @esp
    exit $LASTEXITCODE
} finally { Pop-Location }
