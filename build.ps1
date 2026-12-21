& "$PSScriptRoot\build.cmd"
if ($LASTEXITCODE) { throw 'QuickNote build failed' }
