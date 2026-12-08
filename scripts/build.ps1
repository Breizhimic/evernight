<#
.SYNOPSIS
    Configure et compile le projet avec MSVC + Ninja.

.DESCRIPTION
    Si cl.exe n'est pas dans le PATH, le script charge l'environnement
    "Developer PowerShell" de Visual Studio (compilateur, CMake, Ninja).
    Cet environnement reste actif dans la console une fois le script fini.
    (Fichier volontairement en ASCII : PowerShell 5.1 lit les .ps1 sans BOM en ANSI.)

.EXAMPLE
    .\scripts\build.ps1            # Release
    .\scripts\build.ps1 debug      # Debug
#>
param(
    [ValidateSet('debug', 'release')]
    [string]$Preset = 'release'
)

$ErrorActionPreference = 'Stop'

if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { throw "vswhere.exe introuvable : installer Visual Studio Build Tools 2022." }

    # Instance Visual Studio qui contient le compilateur C++ x64
    $vsPath = & $vswhere -latest -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath
    if (-not $vsPath) { throw "Aucune installation Visual Studio avec les outils C++ (MSVC x64)." }

    Write-Host "Environnement MSVC : $vsPath"
    Import-Module (Join-Path $vsPath 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $vsPath -SkipAutomaticLocation `
        -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
}

Push-Location (Join-Path $PSScriptRoot '..')
try {
    cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "Echec de la configuration CMake ($LASTEXITCODE)." }

    cmake --build --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "Echec de la compilation ($LASTEXITCODE)." }

    Write-Host "OK : build\$Preset\Evernight.exe"
}
finally {
    Pop-Location
}
