param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$RomPath
)
$ErrorActionPreference = 'Stop'
$Package = (Resolve-Path -LiteralPath $Package).Path
$RomPath = (Resolve-Path -LiteralPath $RomPath).Path
$cli = Join-Path $Package 'LordlyCaliber-cli.exe'
$runDirectory = Join-Path $env:TEMP ('portable-scene-import-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runDirectory | Out-Null
$browser = Join-Path $runDirectory 'browser.json'
$native = Join-Path $runDirectory 'native.json'
$archive = Join-Path $runDirectory 'scenes.lcproject'
$reopened = Join-Path $runDirectory 'reopened.json'
$utf8 = [Text.UTF8Encoding]::new($false)
[IO.File]::WriteAllText($browser, '{"format":"ob64-cutscene-project","schemaVersion":2,"sourceRevision":"us-rev0","scenes":[]}', $utf8)
$saved = @{}
foreach ($key in @('PATH','QT_PLUGIN_PATH','QT_QPA_PLATFORM_PLUGIN_PATH','QTDIR','LORDLY_N64_TOOLCHAIN')) {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key,'Process')
    [Environment]::SetEnvironmentVariable($key,$null,'Process')
}
try {
    $env:PATH = "$env:WINDIR/System32;$env:WINDIR"
    $errors = Join-Path $runDirectory 'browser-errors.txt'
    $process = Start-Process -FilePath $cli -ArgumentList "--rom `"$RomPath`" --project `"$browser`" --directors" -WindowStyle Hidden -Wait -PassThru -RedirectStandardError $errors
    if ($process.ExitCode -eq 0 -or [IO.File]::ReadAllText($errors) -notmatch 'Unconverted browser scenes') {
        throw 'Packaged CLI did not explicitly reject browser scene JSON.'
    }
    & $cli --rom $RomPath --save-project $native | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Failed to create a native project.' }
    $manifest = [IO.File]::ReadAllText($native) | ConvertFrom-Json
    # Retail selector 91 identifies Director resource 26981122 on US revision zero.
    $scenes = @{version=2; programs=@{}; authored=@(); replacementNames=@{'26981122'='Portable scene'}}
    $manifest | Add-Member -NotePropertyName scenePrograms -NotePropertyValue $scenes -Force
    [IO.File]::WriteAllText($native, ($manifest | ConvertTo-Json -Depth 100), $utf8)
    & $cli --rom $RomPath --project $native --save-project $archive | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Failed to save native scene project.' }
    & $cli --rom $RomPath --project $archive --save-project $reopened | Out-Null
    if ($LASTEXITCODE -ne 0 -or
        ([IO.File]::ReadAllText($reopened) | ConvertFrom-Json).scenePrograms.replacementNames.'26981122' -cne 'Portable scene') {
        throw 'Packaged CLI did not retain the native scene name.'
    }
} finally {
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key,$saved[$key],'Process') }
}
Write-Output "PASS: isolated browser scene rejection and native scene archive round trip. Evidence: $runDirectory"
