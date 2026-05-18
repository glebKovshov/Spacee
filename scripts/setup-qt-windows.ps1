param(
    [ValidateSet('msvc_64')]
    [string]$Kit = 'msvc_64',

    [string]$QtVersion = '5.9.9',

    [string]$SevenZip = ''
)

$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RepoRoot = Resolve-Path -LiteralPath (Join-Path $ScriptDir '..')
$QtRoot = Join-Path $RepoRoot.Path 'qt'
$ArchiveDir = Join-Path $QtRoot "archives\$Kit"
$TargetDir = Join-Path $QtRoot "$QtVersion\$Kit"
$ExtractDir = Join-Path $QtRoot "_extract_$Kit"
$InternalKit = 'msvc2017_64'

function Resolve-SevenZip {
    param([string]$RequestedPath)

    if ($RequestedPath -and (Test-Path -LiteralPath $RequestedPath)) {
        return (Resolve-Path -LiteralPath $RequestedPath).Path
    }

    foreach ($Name in @('7z.exe', '7zz.exe', '7za.exe')) {
        $Command = Get-Command $Name -ErrorAction SilentlyContinue
        if ($Command) {
            return $Command.Source
        }
    }

    foreach ($Candidate in @(
        'C:\Program Files\7-Zip\7z.exe',
        'C:\Program Files (x86)\7-Zip\7z.exe'
    )) {
        if (Test-Path -LiteralPath $Candidate) {
            return $Candidate
        }
    }

    throw '7-Zip was not found. Install 7-Zip or pass -SevenZip C:\Path\To\7z.exe'
}

function Assert-InQtRoot {
    param([string]$Path)

    $FullPath = [System.IO.Path]::GetFullPath($Path)
    $QtFullPath = [System.IO.Path]::GetFullPath($QtRoot)

    if (-not $FullPath.StartsWith($QtFullPath, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to operate outside qt root: $FullPath"
    }
}

function Copy-Merged {
    param(
        [string]$Source,
        [string]$Destination
    )

    Assert-InQtRoot $Destination

    if (-not (Test-Path -LiteralPath $Destination)) {
        New-Item -ItemType Directory -Path $Destination | Out-Null
    }

    Get-ChildItem -LiteralPath $Source -Force | ForEach-Object {
        $DestinationPath = Join-Path $Destination $_.Name
        if ($_.PSIsContainer) {
            Copy-Merged -Source $_.FullName -Destination $DestinationPath
        } else {
            Copy-Item -LiteralPath $_.FullName -Destination $DestinationPath -Force
        }
    }
}

function Move-ArchivesToStore {
    New-Item -ItemType Directory -Path $ArchiveDir -Force | Out-Null
    New-Item -ItemType Directory -Path $TargetDir -Force | Out-Null

    Get-ChildItem -LiteralPath $TargetDir -Filter '*.7z' -File -ErrorAction SilentlyContinue |
        ForEach-Object {
            Move-Item -LiteralPath $_.FullName -Destination (Join-Path $ArchiveDir $_.Name) -Force
        }
}

function Find-Archive {
    param([string]$Module)

    $Match = Get-ChildItem -LiteralPath $ArchiveDir -File -Filter "$QtVersion-*${Module}-Windows-*-X86_64.7z" |
        Select-Object -First 1

    if (-not $Match) {
        throw "Missing $Module archive in $ArchiveDir"
    }

    return $Match.FullName
}

function Remove-TargetKit {
    if (Test-Path -LiteralPath $TargetDir) {
        $ResolvedTarget = Resolve-Path -LiteralPath $TargetDir
        Assert-InQtRoot $ResolvedTarget.Path

        if ([System.IO.Path]::GetFileName($ResolvedTarget.Path) -ne $Kit) {
            throw "Refusing to delete unexpected target path: $($ResolvedTarget.Path)"
        }

        Remove-Item -LiteralPath $ResolvedTarget.Path -Recurse -Force
    }

    New-Item -ItemType Directory -Path $TargetDir -Force | Out-Null
}

$SevenZipPath = Resolve-SevenZip -RequestedPath $SevenZip

Move-ArchivesToStore
$QtBaseArchive = Find-Archive -Module 'qtbase'
$QtSvgArchive = Find-Archive -Module 'qtsvg'
$QtToolsArchive = Find-Archive -Module 'qttools'

if (Test-Path -LiteralPath $ExtractDir) {
    Assert-InQtRoot $ExtractDir
    Remove-Item -LiteralPath $ExtractDir -Recurse -Force
}
New-Item -ItemType Directory -Path $ExtractDir -Force | Out-Null

foreach ($Archive in @($QtBaseArchive, $QtSvgArchive, $QtToolsArchive)) {
    & $SevenZipPath x $Archive "-o$ExtractDir" -y | Out-Host
    if ($LASTEXITCODE -ne 0) {
        throw "7-Zip failed to extract $Archive"
    }
}

Remove-TargetKit

$SourceKits = Get-ChildItem -LiteralPath $ExtractDir -Directory -Recurse |
    Where-Object { $_.FullName -like "*\$QtVersion\$InternalKit" } |
    Sort-Object FullName

if (-not $SourceKits) {
    throw "Could not find extracted Qt kit path */$QtVersion/$InternalKit"
}

foreach ($SourceKit in $SourceKits) {
    Copy-Merged -Source $SourceKit.FullName -Destination $TargetDir
}

$QtConfPath = Join-Path $TargetDir 'bin\qt.conf'
New-Item -ItemType Directory -Path (Split-Path -Parent $QtConfPath) -Force | Out-Null
Set-Content -LiteralPath $QtConfPath -Value "[Paths]`nPrefix=.." -Encoding ASCII

$Required = @(
    'bin\qmake.exe',
    'bin\moc.exe',
    'bin\uic.exe',
    'bin\rcc.exe',
    'bin\windeployqt.exe',
    'bin\Qt5Core.dll',
    'bin\Qt5Gui.dll',
    'bin\Qt5Widgets.dll',
    'lib\cmake\Qt5\Qt5Config.cmake',
    'lib\cmake\Qt5Widgets\Qt5WidgetsConfig.cmake'
)

$Missing = @($Required | Where-Object { -not (Test-Path -LiteralPath (Join-Path $TargetDir $_)) })
if ($Missing.Count -gt 0) {
    throw "Qt kit is missing required files: $($Missing -join ', ')"
}

Remove-Item -LiteralPath $ExtractDir -Recurse -Force

Write-Output "Windows Qt kit is ready: $TargetDir"
Write-Output "Archives are stored in: $ArchiveDir"
