$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\build.ps1" -Test
$directory = Join-Path $PSScriptRoot 'artifacts\tests'
$process = Start-Process -FilePath "$directory\QuickNote.Tests.exe" -WorkingDirectory $directory -PassThru -WindowStyle Hidden
if (!$process.WaitForExit(45000)) {
    $process.Kill()
    throw 'Regression test timeout'
}
if ($process.ExitCode -ne 0) {
    if (Test-Path "$directory\test-error.log") {
        Get-Content "$directory\test-error.log" -Encoding UTF8
    }
    throw "Regression tests failed ($($process.ExitCode))"
}
Write-Host 'QuickNote regression tests passed.'
