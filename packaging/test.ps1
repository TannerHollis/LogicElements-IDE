# Unpacks the zip that people download, and runs the self-tests and the command line tools from it, without Qt or a compiler on the PATH.
$ErrorActionPreference = "Stop"
$zip = Get-ChildItem "$PSScriptRoot/../dist/*-windows-x64.zip"
if (@($zip).Count -ne 1) { throw "Expected one zip in dist, found $(@($zip).Count)" }
$folder = Join-Path ([IO.Path]::GetTempPath()) "LogicElements IDE test"  # with spaces, as on many computers
if (Test-Path $folder) { Remove-Item $folder -Recurse -Force }
Expand-Archive $zip $folder
$app = (Get-ChildItem $folder)[0].FullName
$path = $env:PATH
Push-Location "$PSScriptRoot/.."  # some tests read files of the repository
try {
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $output = & "$app\le.exe" compile "packaging\smoke.json" -o "$folder\smoke.lebin"
    if ($LASTEXITCODE) { throw "le.exe compile failed: $output" }
    $output = & "$app\le.exe" sim "$folder\smoke.lebin"
    if ($LASTEXITCODE) { throw "le.exe sim failed: $output" }
    Write-Host "le.exe compiles and simulates"
    $output = & "$app\LogicElements-CLI.exe" compile "$app\examples\Feeder_Relay.lep" --json
    if ($LASTEXITCODE -or -not ($output | Out-String | ConvertFrom-Json).compiles) { throw "LogicElements-CLI compile failed: $output" }
    Write-Host "LogicElements-CLI compiles the feeder relay"

    $run = Start-Process "$app\LogicElements-IDE.exe" "--test" -PassThru
    $null = $run.Handle  # without it, PowerShell forgets the exit code
    if (-not $run.WaitForExit(600000)) { $run.Kill(); throw "The self-tests took longer than ten minutes" }
    if (-not (Test-Path selftest_results.txt)) { throw "The program ended with $($run.ExitCode), without results" }
    Get-Content selftest_results.txt | Select-String "\[FAIL\]|\[EXCEPTION\]|Test Summary" | ForEach-Object { Write-Host $_.Line }
    if ($run.ExitCode) { throw "The self-tests failed" }
} finally {
    $env:PATH = $path
    Remove-Item selftest_results.txt -ErrorAction SilentlyContinue
    Pop-Location
    Remove-Item $folder -Recurse -Force -ErrorAction SilentlyContinue
}
