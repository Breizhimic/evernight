<#
.SYNOPSIS
    Fabrique le dossier jouable d'Evernight : dist\Evernight\.

.DESCRIPTION
    Compile en Release (scripts\build.ps1), puis copie dans dist\Evernight :
    Evernight.exe, assets\, shaders\ et LISEZMOI.txt. L'exe y est passe en
    application fenetree (sans console, editbin /SUBSYSTEM:WINDOWS) et un
    fichier evernight.dist signale au jeu qu'il est dans un dossier jouable :
    il n'y lit que ses propres fichiers et ecrit parties, reglages et journal
    dans %APPDATA%\Evernight.
    Le dossier se copie tel quel sur un autre PC Windows 64 bits (runtime C++
    lie dans l'exe : rien a installer).
    (Fichier volontairement en ASCII : PowerShell 5.1 lit les .ps1 sans BOM en ANSI.)

.PARAMETER Shortcut
    Cree aussi un raccourci "Evernight" sur le bureau.

.PARAMETER Zip
    Cree aussi dist\Evernight-<version>.zip (a partager).

.EXAMPLE
    .\scripts\package.ps1
    .\scripts\package.ps1 -Shortcut -Zip
#>
param(
    [switch]$Shortcut,
    [switch]$Zip
)

$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$version = '0.1.0'

# 1. Compilation (charge aussi l'environnement MSVC : editbin.exe).
& (Join-Path $PSScriptRoot 'build.ps1') release
$build = Join-Path $root 'build\release'
$exe = Join-Path $build 'Evernight.exe'
if (-not (Test-Path $exe)) { throw "Evernight.exe introuvable dans $build." }

# 2. Dossier jouable, refait a neuf (seulement dist\Evernight).
$dist = Join-Path $root 'dist\Evernight'
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item $exe $dist
# Du projet, pas du dossier de compilation : celui-ci garde les fichiers supprimes depuis.
Copy-Item (Join-Path $root 'assets') (Join-Path $dist 'assets') -Recurse
Copy-Item (Join-Path $root 'shaders') (Join-Path $dist 'shaders') -Recurse
Copy-Item (Join-Path $PSScriptRoot 'dist\LISEZMOI.txt') $dist
# Fichiers de travail inutiles au jeu.
Get-ChildItem (Join-Path $dist 'assets') -Recurse -File -Include '.gitkeep', 'preview_*.png' | Remove-Item -Force
Set-Content -Path (Join-Path $dist 'evernight.dist') -Encoding ASCII -Value @(
    'Evernight : dossier jouable (scripts\package.ps1).',
    'Le jeu lit ses fichiers ici et ecrit parties, reglages et journal dans %APPDATA%\Evernight.'
)

# 3. Sans console : sous-systeme Windows (le point d'entree main reste le meme).
$distExe = Join-Path $dist 'Evernight.exe'
if (Get-Command editbin.exe -ErrorAction SilentlyContinue) {
    editbin.exe /NOLOGO /SUBSYSTEM:WINDOWS $distExe | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "editbin a echoue ($LASTEXITCODE)." }
} else {
    Write-Warning "editbin.exe introuvable : Evernight.exe ouvrira aussi une console."
}

# 4. Options : raccourci sur le bureau, archive zip.
if ($Shortcut) {
    $desktop = [Environment]::GetFolderPath('Desktop')
    $shell = New-Object -ComObject WScript.Shell
    $link = $shell.CreateShortcut((Join-Path $desktop 'Evernight.lnk'))
    $link.TargetPath = $distExe
    $link.WorkingDirectory = $dist
    $link.IconLocation = "$distExe,0"
    $link.Description = 'Evernight'
    $link.Save()
    Write-Host "Raccourci : $desktop\Evernight.lnk"
}
if ($Zip) {
    $archive = Join-Path $root "dist\Evernight-$version.zip"
    if (Test-Path $archive) { Remove-Item -Force $archive }
    Compress-Archive -Path $dist -DestinationPath $archive
    Write-Host ("Archive : {0} ({1:N0} Mo)" -f $archive, ((Get-Item $archive).Length / 1MB))
}

$size = (Get-ChildItem $dist -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("OK : {0} ({1:N0} Mo). Lancer : {0}\Evernight.exe" -f $dist, $size)