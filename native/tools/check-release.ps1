param(
    [Parameter(Mandatory)][string]$Zip,
    [Parameter(Mandatory)][string]$ExpectedCommit,
    [switch]$RequireClean
)
$ErrorActionPreference = 'Stop'
$sourceRoot = Split-Path -Parent $PSScriptRoot
$Zip = (Resolve-Path -LiteralPath $Zip).Path
$zipName = [IO.Path]::GetFileName($Zip)
$packageName = [IO.Path]::GetFileNameWithoutExtension($Zip)
$checksum = (Get-Content -LiteralPath ($Zip + '.sha256') -Raw).Trim()
$actualZipHash = (Get-FileHash -LiteralPath $Zip -Algorithm SHA256).Hash.ToLowerInvariant()
if ($checksum -cne "$actualZipHash  $zipName") { throw 'Release ZIP checksum mismatch.' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($Zip)
try {
    $entries = @{}
    foreach ($entry in $archive.Entries) {
        $name = $entry.FullName.Replace('\', '/')
        if ((!$name.StartsWith($packageName + '/', [StringComparison]::Ordinal) -and $name -cne 'attestations.jsonl') -or
            $name -match '(^|/)\.\.?(/|$)|:' -or $entries.ContainsKey($name)) {
            throw "Unexpected release archive path: $name"
        }
        $entries[$name] = $true
    }
} finally { $archive.Dispose() }
$checkRoot = Join-Path $env:TEMP ('lc-release-check-' + [guid]::NewGuid().ToString('N'))
[IO.Compression.ZipFile]::ExtractToDirectory($Zip, $checkRoot)
$package = Join-Path $checkRoot $packageName
$catalogs = @('library-imports.json','rom-owners.json','rom-index.json','owners.json','effect-owners.json','shiftable-scopes.json')
$accepted = Join-Path $package 'game/accepted'
$nodeExe = (Get-Command node -ErrorAction Stop).Source
& $nodeExe (Join-Path $PSScriptRoot 'check-catalog-identity.cjs') $accepted @catalogs
if ($LASTEXITCODE -ne 0) { throw 'All six accepted catalogs must share the same revision and fingerprint.' }
$metadata = Get-Content -LiteralPath (Join-Path $package 'build-info.json') -Raw | ConvertFrom-Json
if ($metadata.sourceCommit -cne $ExpectedCommit) { throw 'Release source commit mismatch.' }
if ($metadata.schemaVersion -ne 1 -or $metadata.sourceHasChanges -isnot [bool] -or
    [string]::IsNullOrWhiteSpace($metadata.version)) { throw 'Invalid release metadata.' }
if ($RequireClean -and $metadata.sourceHasChanges) { throw 'Release was made from modified source.' }
$files = @(Get-ChildItem -LiteralPath $package -File -Recurse)
$recorded = @{}
$sha256 = [Security.Cryptography.SHA256]::Create()
try {
    foreach ($line in (Get-Content -LiteralPath (Join-Path $package 'FILES.sha256'))) {
        if ($line -cnotmatch '^([0-9a-f]{64})  (.+)$') { throw 'Malformed package file checksum.' }
        $digest = $Matches[1]; $name = $Matches[2]
        if ($name -match '(^|/)\.\.?(/|$)|:|\\' -or $name.StartsWith('/') -or $recorded.ContainsKey($name)) {
            throw "Unexpected package manifest path: $name"
        }
        $path = Join-Path $package $name
        $actual = [BitConverter]::ToString($sha256.ComputeHash([IO.File]::ReadAllBytes($path))).Replace('-', '').ToLowerInvariant()
        if ($actual -cne $digest) { throw "Package checksum mismatch: $name" }
        $recorded[$name] = $true
    }
} finally { $sha256.Dispose() }
if ($recorded.Count -ne $files.Count - 1 -or $recorded.ContainsKey('FILES.sha256')) {
    throw 'Package manifest does not cover exactly the shipped files.'
}
$required = @('LordlyCaliber.exe', 'LordlyCaliber-cli.exe', 'qt.conf', 'Qt6Core.dll', 'Qt6Gui.dll',
    'Qt6Widgets.dll', 'Qt6Svg.dll', 'msvcp140.dll', 'vcruntime140.dll',
    'platforms/qwindows.dll', 'imageformats/qgif.dll', 'imageformats/qjpeg.dll', 'imageformats/qsvg.dll',
    'iconengines/qsvgicon.dll', 'styles/qmodernwindowsstyle.dll', 'README.md', 'THIRD-PARTY.md', 'VERIFY-BUILD.md',
    'licenses/LordlyCaliber.txt', 'game/README.md', 'dependencies.json', 'build-info.json',
    'reference/agent-cli.md', 'reference/agent-workflows.md', 'reference/agent-game-code.md',
    'reference/agent-patch-example.py', 'reference/agent-research-workbook.md',
    'reference/agent-routine-check.md', 'reference/agent-extension-selection.md',
    'reference/lordly_client.py', 'reference/game-systems.md', 'reference/players-companion.html',
    'dependency-sources/toolchain.json', 'dependency-sources/toolchain-distribution.json',
    'dependency-sources/toolchain-source/README.md', 'dependency-sources/dependency-sources.json')
foreach ($name in $required) {
    if (!$recorded.ContainsKey($name)) { throw "Missing release component: $name" }
}
if ($files | Where-Object { $_.Name -like 'Qt6Qml*.dll' }) { throw 'Unexpected Qt QML runtime in release.' }
$companion = Join-Path (Split-Path $sourceRoot) 'docs/player-wiki.html'
if ((Get-FileHash -LiteralPath (Join-Path $package 'reference/players-companion.html')).Hash -ne
    (Get-FileHash -LiteralPath $companion).Hash) { throw 'Packaged Player Companion differs from the repository copy.' }
$index = [IO.File]::ReadAllText((Join-Path $package 'reference/game-systems.md'))
foreach ($link in [regex]::Matches($index, '\]\(([\w-]+\.md)\)')) {
    if (!$recorded.ContainsKey('reference/' + $link.Groups[1].Value)) {
        throw "Missing chapter linked from the game systems guide: $($link.Groups[1].Value)"
    }
}
if ($files | Where-Object { $_.Extension -in @('.v64', '.z64', '.n64') }) { throw 'A release must not contain ROM files.' }
foreach ($pin in (Get-Content -LiteralPath (Join-Path $sourceRoot 'rebuild/toolchain.json') -Raw | ConvertFrom-Json).tools.PSObject.Properties) {
    if ((Get-FileHash -LiteralPath (Join-Path $package "n64-toolchain/$($pin.Name)") -Algorithm SHA256).Hash -ne $pin.Value) {
        throw "Packaged N64 tool identity mismatch: $($pin.Name)"
    }
}
foreach ($record in (Get-Content -LiteralPath (Join-Path $sourceRoot 'rebuild/dependency-sources.json') -Raw | ConvertFrom-Json)) {
    if ((Get-FileHash -LiteralPath (Join-Path $package "dependency-sources/$($record.file)") -Algorithm SHA256).Hash -ne $record.sha256) {
        throw "Packaged dependency source mismatch: $($record.file)"
    }
}
$saved = @{}
foreach ($key in @('PATH', 'QT_PLUGIN_PATH', 'QT_QPA_PLATFORM_PLUGIN_PATH', 'QT_QPA_PLATFORM', 'QTDIR',
                   'LORDLY_N64_TOOLCHAIN', 'QT_COMMAND_LINE_PARSER_NO_GUI_MESSAGE_BOXES')) {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
    [Environment]::SetEnvironmentVariable($key, $null, 'Process')
}
try {
    $env:PATH = "$env:WINDIR\System32;$env:WINDIR"
    $env:QT_COMMAND_LINE_PARSER_NO_GUI_MESSAGE_BOXES = '1'
    $versions = @{}
    foreach ($name in @('LordlyCaliber', 'LordlyCaliber-cli')) {
        $output = Join-Path $checkRoot "$name-version.txt"
        $errors = Join-Path $checkRoot "$name-errors.txt"
        $process = Start-Process -FilePath (Join-Path $package "$name.exe") -ArgumentList '--version' -WorkingDirectory $package -WindowStyle Hidden -PassThru -RedirectStandardOutput $output -RedirectStandardError $errors
        if (!$process.WaitForExit(30000)) {
            Stop-Process -Id $process.Id
            throw "$name startup timed out. See $errors"
        }
        $process.WaitForExit()
        if ($null -ne $process.ExitCode -and $process.ExitCode -ne 0) { throw "$name startup failed: $(Get-Content -LiteralPath $errors -Raw)" }
        $versions[$name] = (Get-Content -LiteralPath $output -Raw).Trim()
        if (!$versions[$name].StartsWith("$name ")) { throw "Unexpected $name version output." }
    }
    if ($versions['LordlyCaliber'] -cne $versions['LordlyCaliber-cli'].Replace('LordlyCaliber-cli ', 'LordlyCaliber ')) {
        throw 'GUI and CLI versions do not match.'
    }
    $catalog = & (Join-Path $package 'LordlyCaliber-cli.exe') --schema | ConvertFrom-Json
    if ($LASTEXITCODE -ne 0 -or $catalog.schemaVersion -ne 1) { throw 'Packaged CLI schema is unavailable.' }
    $chapter = & (Join-Path $package 'LordlyCaliber-cli.exe') --system damage
    if ($LASTEXITCODE -ne 0 -or !($chapter -cmatch '^## Modder reference')) {
        throw 'Packaged CLI cannot open the damage chapter and modder reference without a ROM.'
    }
    foreach ($operation in @('search','choices','patch.check','routine.check','extension.options')) {
        if (!$catalog.operations.PSObject.Properties[$operation]) { throw "Missing packaged operation: $operation" }
    }
    & (Join-Path $PSScriptRoot 'check-windows-file-info.ps1') -Directory $package -Version $versions['LordlyCaliber'].Substring('LordlyCaliber '.Length)
    & (Join-Path $package 'n64-toolchain/mips-kmc-elf-as.exe') --version | Select-Object -First 1
    if ($LASTEXITCODE -ne 0) { throw 'Packaged assembler could not start.' }
} finally {
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, $saved[$key], 'Process') }
}
Write-Output "PASS: ZIP integrity, $($recorded.Count) files, dependency identities, source commit and isolated GUI/CLI/tool startup. Checked package: $package"
