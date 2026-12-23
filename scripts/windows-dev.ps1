# Per-user Windows deployment. CMake invokes the install path only for opted-in builds.
[CmdletBinding(DefaultParameterSetName = 'Install')]
param(
    [Parameter(Mandatory, ParameterSetName = 'Install')][string]$BuildDir,
    [Parameter(Mandatory, ParameterSetName = 'Install')][string]$CMake,
    [Parameter(Mandatory, ParameterSetName = 'Remove')][switch]$Uninstall
)
$ErrorActionPreference = 'Stop'
$programs = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Programs'
$root = Join-Path $programs 'ThickMarks'
$exe = Join-Path $root 'bin\ThickMarks.exe'
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'ThickMarks.lnk'
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\ThickMarks.Dev'
$manifest = '.thickmarks-dev-files'
$remover = Join-Path $root 'Uninstall.ps1'

# Only replace a tree created here. Never follow junctions or delete extra files
# such as a scratchpad saved inside the installation.
function Get-ThickMarksFiles([string]$Directory) {
    foreach ($item in Get-ChildItem -LiteralPath $Directory -Force) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Unexpected link in ThickMarks installation: $($item.FullName)"
        }
        if ($item.PSIsContainer) {
            Get-ThickMarksFiles $item.FullName
        } else {
            $item.FullName
        }
    }
}

$installed = Test-Path -LiteralPath $root
if ($installed) {
    $item = Get-Item -LiteralPath $root -Force
    $list = Join-Path $root $manifest
    if (!$item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        !(Test-Path -LiteralPath $list -PathType Leaf)) {
        throw "Refusing to replace an unmanaged installation at $root"
    }
    $files = @(Get-ThickMarksFiles $root)
    $owned = Get-Content -LiteralPath $list -Encoding UTF8
    foreach ($file in $files) {
        if ($file -ne $list -and $owned -notcontains $file.Substring($root.Length + 1)) {
            throw "Move this extra file out of the ThickMarks installation first: $file"
        }
    }
    if (Get-Process -Name ThickMarks -ErrorAction SilentlyContinue | Where-Object Path -eq $exe) {
        if ($Uninstall) { throw 'Close ThickMarks before uninstalling.' }
        Write-Warning 'ThickMarks is open. Close it and rebuild Release to update the installation.'
        return
    }
}

$shell = New-Object -ComObject WScript.Shell
$link = $shell.CreateShortcut($shortcut)
$hadShortcut = Test-Path -LiteralPath $shortcut
$hadKey = Test-Path -LiteralPath $key
if ($hadShortcut -and $link.TargetPath -ne $exe) {
    throw "Another program owns $shortcut"
}
if ($hadKey -and (Get-ItemProperty -LiteralPath $key).InstallLocation -ne $root) {
    throw "Another installation owns $key"
}

if ($Uninstall) {
    if ($PSCommandPath -ne $remover) { throw 'Use the installed ThickMarks uninstaller.' }
    Remove-Item -LiteralPath $root -Recurse -Force
    if ($hadShortcut) { Remove-Item -LiteralPath $shortcut }
    if ($hadKey) { Remove-Item -LiteralPath $key }
    return
}

# Deploy beside the installed tree so the final renames stay on the same volume.
$id = [Guid]::NewGuid().ToString('N')
$stage = Join-Path $programs "ThickMarks.stage-$id"
$backup = Join-Path $programs "ThickMarks.old-$id"
[IO.Directory]::CreateDirectory($stage) | Out-Null
try {
    $log = & $CMake --install $BuildDir --config Release --prefix $stage
    if ($LASTEXITCODE) { throw "ThickMarks deployment failed.`n$($log -join [Environment]::NewLine)" }
    foreach ($required in 'bin\ThickMarks.exe', 'bin\Qt6Core.dll', 'plugins\platforms\qwindows.dll',
                          'qml\QtQuick\Controls\Basic\qmldir', 'share\ThickMarks\VERSION') {
        if (!(Test-Path -LiteralPath (Join-Path $stage $required) -PathType Leaf)) {
            throw "Missing deployment file: $required"
        }
    }
    Copy-Item -LiteralPath $PSCommandPath -Destination (Join-Path $stage 'Uninstall.ps1')
    $paths = @(Get-ThickMarksFiles $stage | ForEach-Object { $_.Substring($stage.Length + 1) })
    Set-Content -LiteralPath (Join-Path $stage $manifest) -Value $paths -Encoding UTF8
    $version = (Get-Content -LiteralPath (Join-Path $stage 'share\ThickMarks\VERSION') -Raw).Trim()

    if ($installed) { [IO.Directory]::Move($root, $backup) }
    try {
        [IO.Directory]::Move($stage, $root)
        $link.TargetPath = $exe
        $link.WorkingDirectory = Split-Path $exe
        $link.IconLocation = "$exe,0"
        $link.Save()

        $powershell = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
        $properties = @{
            DisplayName = 'ThickMarks'
            DisplayVersion = $version
            DisplayIcon = "$exe,0"
            InstallLocation = $root
            UninstallString = "`"$powershell`" -NoProfile -File `"$remover`" -Uninstall"
        }
        if (!$hadKey) { New-Item -Path $key -Force | Out-Null }
        foreach ($property in $properties.GetEnumerator()) {
            Set-ItemProperty -LiteralPath $key -Name $property.Key -Value $property.Value
        }
        foreach ($name in 'NoModify', 'NoRepair') {
            New-ItemProperty -LiteralPath $key -Name $name -PropertyType DWord -Value 1 -Force | Out-Null
        }
    } catch {
        if (!(Test-Path -LiteralPath $stage)) {
            [IO.Directory]::Move($root, $stage)
            if (!$hadShortcut -and (Test-Path -LiteralPath $shortcut)) { Remove-Item -LiteralPath $shortcut }
            if (!$hadKey -and (Test-Path -LiteralPath $key)) { Remove-Item -LiteralPath $key }
        }
        if ($installed) { [IO.Directory]::Move($backup, $root) }
        throw
    }
    if ($installed) { Remove-Item -LiteralPath $backup -Recurse -Force }
    Write-Host "Installed ThickMarks $version for the current user at $root"
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
}
