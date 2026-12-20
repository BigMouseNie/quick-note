$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\build.ps1"
$folder = Join-Path $PSScriptRoot 'artifacts\native'
$test = Start-Process -FilePath "$folder\QuickNote.exe" -ArgumentList '--self-test' -WindowStyle Hidden -PassThru
if (!$test.WaitForExit(45000)) {
    $test.Kill()
    throw 'Native regression test timeout'
}
if ($test.ExitCode) {
    if (Test-Path "$folder\error.log") { Get-Content "$folder\error.log" }
    throw "Native regression failed ($($test.ExitCode))"
}
Write-Host 'Native QuickNote regression tests passed.'
