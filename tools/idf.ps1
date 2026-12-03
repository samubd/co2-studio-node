<#
.SYNOPSIS
  Lancia idf.py dentro WSL2 (ESP-IDF in ~/esp/esp-idf) da un terminale Windows.
.EXAMPLE
  tools/idf.ps1 --version
  tools/idf.ps1 -Project firmware/bringup set-target esp32s2
  tools/idf.ps1 -Project firmware/bringup build
.NOTES
  - Build in ~/build/<nome-progetto> nel filesystem Linux (veloce).
  - Job paralleli: IDF_JOBS (default 4) -> variabile IDF_PY_BUILD_JOBS di idf.py (ninja -j N).
  - Restituisce l'exit code di idf.py.
#>
[CmdletBinding(PositionalBinding=$false)]
param(
    [string]$Project,
    [string]$Distro = 'Ubuntu',
    [string]$IdfPath = '~/esp/esp-idf',
    [int]$Jobs = $(if ($env:IDF_JOBS) { [int]$env:IDF_JOBS } else { 4 }),
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$IdfArgs
)

$ErrorActionPreference = 'Stop'

function ConvertTo-WslPath([string]$p) {
    $full = [System.IO.Path]::GetFullPath($p)
    if ($full -match '^([A-Za-z]):\\(.*)$') {
        return '/mnt/' + $Matches[1].ToLower() + '/' + ($Matches[2] -replace '\\', '/')
    }
    throw "Percorso non convertibile in WSL: $full"
}

# Quote per bash: ' -> '\''
function Quote-Bash([string]$s) { return "'" + ($s -replace "'", "'\''") + "'" }

$cmd = "export IDF_PY_BUILD_JOBS=$Jobs; source $IdfPath/export.sh >/dev/null 2>&1 || { echo 'export.sh fallito (esegui install.sh)' >&2; exit 99; };  "
$argStr = ($IdfArgs | ForEach-Object { Quote-Bash $_ }) -join ' '

if ($Project) {
    if (-not [System.IO.Path]::IsPathRooted($Project)) {
        $repo = Split-Path -Parent $PSScriptRoot
        $Project = Join-Path $repo $Project
    }
    $Project = [System.IO.Path]::GetFullPath($Project)
    if (-not (Test-Path (Join-Path $Project 'CMakeLists.txt'))) { throw "Progetto non trovato: $Project" }
    $name = Split-Path -Leaf $Project
    $wslProj = ConvertTo-WslPath $Project
    # -B e -C sono opzioni globali di idf.py: vanno prima dei comandi
    $cmd += "cd $(Quote-Bash $wslProj) && idf.py -B ~/build/$name $argStr"
} else {
    $cmd += "idf.py $argStr"
}

$tmp = [System.IO.Path]::GetTempFileName()
try {
    # script .sh con LF scritto in un file temporaneo e lanciato da WSL: evita i problemi di quoting di wsl -- bash -lc
    [System.IO.File]::WriteAllText($tmp, ($cmd + "`n"), (New-Object System.Text.UTF8Encoding($false)))
    & wsl.exe -d $Distro -- bash (ConvertTo-WslPath $tmp)
    exit $LASTEXITCODE
} finally {
    Remove-Item $tmp -ErrorAction SilentlyContinue
}
