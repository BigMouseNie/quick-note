param([switch]$Test)
$ErrorActionPreference = 'Stop'
$fx = Join-Path $env:windir 'Microsoft.NET\Framework64\v4.0.30319'
if (!(Test-Path "$fx\csc.exe")) { $fx = Join-Path $env:windir 'Microsoft.NET\Framework\v4.0.30319' }
Push-Location $PSScriptRoot
try {
    $output = 'artifacts\QuickNote.exe'
    $sources = @(Get-ChildItem src -Filter *.cs -File | Sort-Object Name | ForEach-Object FullName)
    $entry = 'QuickNoteDesktop.QuickNote'
    if ($Test) {
        $output = 'artifacts\tests\QuickNote.Tests.exe'
        $sources += @(Get-ChildItem tests -Filter *.cs -File | ForEach-Object FullName)
        $entry = 'QuickNoteDesktop.TestRunner'
    }
    New-Item -ItemType Directory -Path (Split-Path $output) -Force | Out-Null
    $options = @(
        '/nologo', '/target:winexe', '/platform:anycpu', '/optimize+', '/codepage:65001',
        "/main:$entry", "/out:$output", '/win32icon:assets\QuickNote.ico',
        '/resource:src\Main.xaml,Main.xaml', '/resource:src\Settings.xaml,Settings.xaml', '/resource:assets\QuickNote.ico,QuickNote.ico',
        "/r:$fx\WPF\WindowsBase.dll", "/r:$fx\WPF\PresentationCore.dll",
        "/r:$fx\WPF\PresentationFramework.dll", '/r:System.Xaml.dll',
        '/r:System.Windows.Forms.dll', '/r:System.Drawing.dll', '/r:Microsoft.VisualBasic.dll'
    )
    & "$fx\csc.exe" @options @sources
    if ($LASTEXITCODE) { throw "Compilation failed ($LASTEXITCODE)" }
    Write-Host "Built $output"
} finally {
    Pop-Location
}
