param(
    [string]$ToolsRoot = "$env:USERPROFILE\.codex\lordly-native-toolchain",
    [ValidateSet('Release','Debug')][string]$Configuration = 'Release',
    [switch]$Test,
    [switch]$FastTests,
    [switch]$AppOnly,
    [string]$RomPath = '',
    [string]$CompilerLauncher = '',
    [int]$Parallel = 0,
    [int]$TestParallel = 0
)
$ErrorActionPreference = 'Stop'
if ($FastTests) { $Test = $true }
if ($AppOnly -and $Test) { throw '-AppOnly cannot be combined with -Test or -FastTests.' }
$sourceRoot = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsRoot = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsRoot) { throw 'MSVC C++ build tools are required.' }
$vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvarsall.bat'
$environmentLines = & cmd.exe /d /s /c "`"$vcvars`" x64 -vcvars_ver=14.44 >nul && set"
if ($LASTEXITCODE -ne 0) { throw 'Cannot initialize the Qt-supported MSVC 2022 toolset.' }
foreach ($line in $environmentLines) {
    if ($line -match '^([^=]+)=(.*)$') { Set-Item -LiteralPath "Env:$($Matches[1])" -Value $Matches[2] }
}
$qtRoot = Join-Path $ToolsRoot 'Qt\6.12.0\msvc2022_64'
$cmake = Join-Path $ToolsRoot 'cmake-4.4.4-windows-x86_64\bin\cmake.exe'
$ninja = Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
$buildRoot = Join-Path $sourceRoot "build\$Configuration"
if ($CompilerLauncher) {
    $CompilerLauncher = (Get-Command $CompilerLauncher -CommandType Application -ErrorAction Stop).Source
}
$timings = [ordered]@{ configuration = $Configuration; compilerLauncher = $CompilerLauncher; appOnly = [bool]$AppOnly; fastTests = [bool]$FastTests }
$timer = [Diagnostics.Stopwatch]::StartNew()
# Passing an empty launcher also clears a previous cached configuration.
& $cmake -S $sourceRoot -B $buildRoot -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_PREFIX_PATH=$qtRoot" "-DCMAKE_BUILD_TYPE=$Configuration" "-DCMAKE_C_COMPILER_LAUNCHER=$CompilerLauncher" "-DCMAKE_CXX_COMPILER_LAUNCHER=$CompilerLauncher"
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
$timings.configureSeconds = [Math]::Round($timer.Elapsed.TotalSeconds, 2)
$timer.Restart()
$buildArgs = @('--build', $buildRoot)
if ($AppOnly) { $buildArgs += @('--target', 'LordlyCaliber', 'LordlyCaliber-cli') }
if ($Parallel -gt 0) { $buildArgs += @('--parallel', "$Parallel") }
& $cmake @buildArgs
if ($LASTEXITCODE -ne 0) { throw 'Native build failed.' }
$timings.compileSeconds = [Math]::Round($timer.Elapsed.TotalSeconds, 2)
if ($Test) {
    $env:PATH = "$qtRoot\bin;$env:PATH"
    $env:LORDLY_TEST_ROM = $RomPath
    $env:LORDLY_N64_TOOLCHAIN = Join-Path $sourceRoot '.local\n64-toolchain'
    $env:LORDLY_TEST_SCREENSHOT = Join-Path $buildRoot 'workspace.png'
    if (-not $env:QTEST_FUNCTION_TIMEOUT) { $env:QTEST_FUNCTION_TIMEOUT = '900000' }
    $testOutRoot = Join-Path $buildRoot 'test-outputs'
    if (-not $env:LORDLY_SCENE_TEST_OUTPUT) { $env:LORDLY_SCENE_TEST_OUTPUT = Join-Path $testOutRoot 'scene' }
    if (-not $env:LORDLY_AUDIO_TEST_OUTPUT) { $env:LORDLY_AUDIO_TEST_OUTPUT = Join-Path $testOutRoot 'audio' }
    if (-not $env:LORDLY_MOVEMENT_TEST_OUTPUT) { $env:LORDLY_MOVEMENT_TEST_OUTPUT = Join-Path $testOutRoot 'movement' }
    $jobs = if ($TestParallel -gt 0) { $TestParallel } else {
        $cores = [int]($env:NUMBER_OF_PROCESSORS)
        if ($cores -le 0) { 4 } else { [Math]::Min(12, [Math]::Max(4, [int][Math]::Floor($cores / 2))) }
    }
    $timings.testParallel = $jobs
    $ctestArgs = @('--test-dir', $buildRoot, '--output-on-failure', '--parallel', "$jobs")
    if ($FastTests) { $ctestArgs += @('-L', 'fast') }
    Get-ChildItem -LiteralPath $buildRoot -Filter 'engine-test-report*.txt' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    Get-ChildItem -LiteralPath $buildRoot -Filter 'ui-test-report*.txt' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    $timer.Restart()
    & (Join-Path (Split-Path $cmake) 'ctest.exe') @ctestArgs
    $testExit = $LASTEXITCODE
    $timings.testSeconds = [Math]::Round($timer.Elapsed.TotalSeconds, 2)
    Get-ChildItem -LiteralPath $buildRoot -Filter 'engine-test-report*.txt' -ErrorAction SilentlyContinue | Sort-Object Name | ForEach-Object {
        Select-String -LiteralPath $_.FullName -Pattern '^(FAIL!|Totals:)' | ForEach-Object { "$($_.Filename): $($_.Line)" }
    }
    Get-ChildItem -LiteralPath $buildRoot -Filter 'ui-test-report*.txt' -ErrorAction SilentlyContinue | Sort-Object Name | ForEach-Object {
        Select-String -LiteralPath $_.FullName -Pattern '^(FAIL!|Totals:)' | ForEach-Object { "$($_.Filename): $($_.Line)" }
    }
    if ($testExit -ne 0) { throw 'Native tests failed.' }
}
$timings | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $buildRoot 'build-timings.json') -Encoding utf8
Write-Host ($timings | ConvertTo-Json)
