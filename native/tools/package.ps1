param(
    [string]$ToolsRoot = "$env:USERPROFILE\.codex\lordly-native-toolchain",
    [string]$N64Tools = '',
    [string]$Destination = '',
    [switch]$Live
)
$ErrorActionPreference = 'Stop'
$sourceRoot = Split-Path -Parent $PSScriptRoot
$accepted = Join-Path $sourceRoot 'game/accepted'
$catalogs = @('library-imports.json','rom-owners.json','rom-index.json','owners.json','effect-owners.json')
$nodeExe = (Get-Command node -ErrorAction Stop).Source
# C symbols in the binding maps can differ only by case. Windows PowerShell's
# ConvertFrom-Json rejects those keys even when reading just the catalog header.
$checkCatalogs = @'
const fs = require('node:fs'), path = require('node:path');
const [root, ...names] = process.argv.slice(1);
const identities = names.map(name => {
    const catalog = JSON.parse(fs.readFileSync(path.join(root, name), 'utf8'));
    const fingerprint = name === 'owners.json' ? catalog.acceptedFingerprint : catalog.fingerprint;
    if (!/^[0-9a-f]{40}$/i.test(catalog.revision) || !/^[0-9a-f]{64}$/i.test(fingerprint))
        throw Error('Missing or invalid accepted source identity in ' + name);
    return catalog.revision + '/' + fingerprint;
});
if (new Set(identities).size !== 1) process.exitCode = 1;
'@
& $nodeExe -e $checkCatalogs $accepted @catalogs
if ($LASTEXITCODE -ne 0) {
    throw 'The matching C library, ROM maps, export and effect preview catalogs must use the same revision and fingerprint. Regenerate them with generate-accepted-owners.cjs before packaging.'
}
$buildRoot = Join-Path $sourceRoot 'build\Release'
$packageVersion = (Get-Item -LiteralPath (Join-Path $buildRoot 'LordlyCaliber.exe')).VersionInfo.ProductVersion
if ($packageVersion -notmatch '^\d+\.\d+(\.\d+)?$') { throw 'Build an editor with valid Windows version information first.' }
if (!$N64Tools) { $N64Tools = Join-Path $sourceRoot '.local\n64-toolchain' }
if (!$Destination) {
    $Destination = if ($Live) { Join-Path $sourceRoot 'live' }
                   else { Join-Path $sourceRoot ('dist\LordlyCaliber-' + $packageVersion + '-' + (Get-Date -Format 'yyyyMMdd-HHmmss')) }
}
$Destination = [IO.Path]::GetFullPath($Destination)
if ((Test-Path -LiteralPath $Destination) -and !$Live) { throw 'Choose a fresh package directory.' }
if ($Live) {
    $liveExe = Join-Path $Destination 'LordlyCaliber.exe'
    if (Get-Process -Name LordlyCaliber -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $liveExe }) {
        throw 'Save your work and close the live editor before updating it. No running editor was stopped.'
    }
}
foreach ($name in @('LordlyCaliber.exe', 'LordlyCaliber-cli.exe')) {
    if (!(Test-Path -LiteralPath (Join-Path $buildRoot $name))) { throw "Build $name first." }
}
$pins = Get-Content -LiteralPath (Join-Path $sourceRoot 'rebuild\toolchain.json') -Raw | ConvertFrom-Json
foreach ($pin in $pins.tools.PSObject.Properties) {
    if ((Get-FileHash -LiteralPath (Join-Path $N64Tools $pin.Name) -Algorithm SHA256).Hash -ne $pin.Value) {
        throw "N64 tool identity mismatch: $($pin.Name)"
    }
}
& (Join-Path $PSScriptRoot 'fetch-sources.ps1')
New-Item -ItemType Directory -Path $Destination -Force | Out-Null
foreach ($name in @('LordlyCaliber.exe', 'LordlyCaliber-cli.exe')) {
    Copy-Item -LiteralPath (Join-Path $buildRoot $name) -Destination $Destination
}
$qtRoot = Join-Path $ToolsRoot 'Qt\6.12.0\msvc2022_64'
$priorPath = $env:PATH
try {
    $env:PATH = "$qtRoot\bin;$env:PATH"
    & (Join-Path $qtRoot 'bin\windeployqt.exe') --release --no-compiler-runtime --no-translations --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler --skip-plugin-types generic,networkinformation,tls --dir $Destination (Join-Path $Destination 'LordlyCaliber.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Qt deployment failed.' }
} finally { $env:PATH = $priorPath }
# windeployqt includes the Windows desktop plugin. The CLI workspace also needs
# the offscreen plugin on machines without a Qt development installation.
Copy-Item -LiteralPath (Join-Path $qtRoot 'plugins/platforms/qoffscreen.dll') -Destination (Join-Path $Destination 'platforms')
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsRoot = & $vswhere -latest -products '*' -property installationPath
$redist = $null
foreach ($version in (Get-ChildItem -LiteralPath (Join-Path $vsRoot 'VC/Redist/MSVC') -Directory |
        Where-Object { $_.Name -match '^\d+\.\d+\.\d+' } | Sort-Object { [version]$_.Name } -Descending)) {
    $architecture = Join-Path $version.FullName 'x64'
    if (!(Test-Path -LiteralPath $architecture)) { continue }
    $candidate = Get-ChildItem -LiteralPath $architecture -Directory -Filter 'Microsoft.VC*.CRT' |
        Where-Object { (Test-Path -LiteralPath (Join-Path $_.FullName 'vcruntime140.dll')) -and
                      (Test-Path -LiteralPath (Join-Path $_.FullName 'msvcp140.dll')) } | Select-Object -First 1
    if ($candidate) { $redist = $candidate.FullName; break }
}
if (!$redist) { throw 'Required x64 Microsoft redistributable directory is missing.' }
Get-ChildItem -LiteralPath $redist -File -Filter '*.dll' | Copy-Item -Destination $Destination
$toolDest = New-Item -ItemType Directory -Path (Join-Path $Destination 'n64-toolchain') -Force
foreach ($pin in $pins.tools.PSObject.Properties) { Copy-Item -LiteralPath (Join-Path $N64Tools $pin.Name) -Destination $toolDest }
Copy-Item -LiteralPath (Join-Path $sourceRoot 'game') -Destination $Destination -Recurse -Force
if ($Live) {
    # Copy-Item merges directories. Keep retired matching sources out of CLI extractions.
    $sourceLibrary = Join-Path $sourceRoot 'game/accepted/library'
    $liveLibrary = (Resolve-Path -LiteralPath (Join-Path $Destination 'game/accepted/library')).Path
    $retiredDirectory = $null
    foreach ($file in (Get-ChildItem -LiteralPath $liveLibrary -File -Recurse)) {
        $relative = $file.FullName.Substring($liveLibrary.Length + 1)
        if (Test-Path -LiteralPath (Join-Path $sourceLibrary $relative) -PathType Leaf) { continue }
        if (!$retiredDirectory) {
            $retiredDirectory = Join-Path ([IO.Path]::GetTempPath()) ("LordlyCaliber-retired-sources-" + [guid]::NewGuid())
            Write-Output "Preserving retired library files in $retiredDirectory"
        }
        $retiredFile = Join-Path $retiredDirectory $relative
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($retiredFile)) | Out-Null
        Move-Item -LiteralPath $file.FullName -Destination $retiredFile -ErrorAction Stop
    }
}
$reference = New-Item -ItemType Directory -Path (Join-Path $Destination 'reference') -Force
foreach ($name in @('agent-cli.md','agent-workflows.md','agent-game-code.md','agent-patch-example.py','agent-research-workbook.md','agent-routine-check.md','agent-extension-selection.md','lordly_client.py','features.md','architecture.md','export-contracts.md','decomp-intake.md','source-selection-audit.md','source-selection-migration.md','accepted-c-20261120.tsv','accepted-c-20261121.tsv')) {
    Copy-Item -LiteralPath (Join-Path $sourceRoot "docs/$name") -Destination $reference
}
foreach ($name in @('audio-and-sound','battlefield-maps','campaign-world-map','class-category-icons','combat-animations-and-art','dialogue-runtime','names-and-text','rom-and-overlays','saves-and-playtesting','scenario-events','scenario-resources','scene-authoring','terrain-route-preview','world-resources')) {
    Copy-Item -LiteralPath (Join-Path $sourceRoot "docs/$name.md") -Destination $reference
}
Copy-Item -LiteralPath (Join-Path $sourceRoot 'docs/game-systems.md') -Destination $reference
Get-ChildItem -LiteralPath (Join-Path $sourceRoot 'docs') -Filter 'mechanics-*.md' -File | Copy-Item -Destination $reference
$companionSource = Join-Path (Split-Path $sourceRoot) 'docs/player-wiki.html'
Copy-Item -LiteralPath $companionSource -Destination (Join-Path $reference 'players-companion.html')
$gameReadme = Join-Path $Destination 'game/README.md'
$gameReadmeText = [IO.File]::ReadAllText($gameReadme).Replace('(../docs/', '(../reference/')
[IO.File]::WriteAllText($gameReadme, $gameReadmeText, [Text.UTF8Encoding]::new($false))
# Ship the implementation behind the controls, data formats and patch builders.
# The release can then explain its behavior even when a user has only the ZIP.
$editorSources = Join-Path $reference 'editor'
foreach ($folder in @('engine','rebuild','app')) {
    $target = New-Item -ItemType Directory -Path (Join-Path $editorSources $folder) -Force
    Get-ChildItem -LiteralPath (Join-Path $sourceRoot $folder) -File |
        Where-Object { $_.Extension -in '.cpp','.h','.inc','.cmake' } |
        Copy-Item -Destination $target
}
$licenses = New-Item -ItemType Directory -Path (Join-Path $Destination 'licenses') -Force
foreach ($name in @('mips-binutils-2','mips-gcc-2','qtbase-6','qtsvg-6')) {
    Copy-Item -LiteralPath (Join-Path $sourceRoot "licenses/$name") -Destination $licenses -Recurse -Force
}
Copy-Item -LiteralPath (Join-Path (Split-Path $sourceRoot) 'LICENSE') -Destination (Join-Path $Destination 'licenses\LordlyCaliber.txt')
$readme = Get-Content -LiteralPath (Join-Path $sourceRoot 'README.md') -Raw
$readme = $readme.Replace('(docs/agent-cli.md)', '(reference/agent-cli.md)')
$readme = $readme -replace '\A# Lordly Caliber[^\r\n]*', "# Lordly Caliber $packageVersion"
[IO.File]::WriteAllText((Join-Path $Destination 'README.md'), $readme, [Text.UTF8Encoding]::new($false))
Copy-Item -LiteralPath (Join-Path $sourceRoot 'THIRD-PARTY.md') -Destination $Destination
Copy-Item -LiteralPath (Join-Path $sourceRoot 'VERIFY-BUILD.md') -Destination $Destination
Copy-Item -LiteralPath (Join-Path $sourceRoot 'dependencies.json') -Destination $Destination
$sources = New-Item -ItemType Directory -Path (Join-Path $Destination 'dependency-sources') -Force
Copy-Item -LiteralPath (Join-Path $sourceRoot 'third_party/vadpcm') -Destination $sources -Recurse -Force
foreach ($record in (Get-Content -LiteralPath (Join-Path $sourceRoot 'rebuild\dependency-sources.json') -Raw | ConvertFrom-Json)) {
    Copy-Item -LiteralPath (Join-Path $sourceRoot ('.local\dependency-sources\' + $record.file)) -Destination $sources
}
Copy-Item -LiteralPath (Join-Path $sourceRoot 'rebuild\toolchain-source') -Destination $sources -Recurse -Force
Copy-Item -LiteralPath (Join-Path $sourceRoot 'rebuild\dependency-sources.json') -Destination $sources
foreach ($name in @('toolchain.json', 'toolchain-distribution.json', 'TOOLCHAIN-DISTRIBUTION.md')) {
    Copy-Item -LiteralPath (Join-Path $sourceRoot "rebuild/$name") -Destination $sources
}
Set-Content -LiteralPath (Join-Path $Destination 'qt.conf') -Value "[Paths]`nPrefix=." -Encoding ascii
& $nodeExe (Join-Path $PSScriptRoot 'generate-search-corpus.cjs') $Destination (Join-Path $Destination 'reference\search-corpus.json')
if ($LASTEXITCODE -ne 0) { throw 'Failed to generate packaged search corpus.' }
if ($Live) { Write-Output "Live editor: $Destination\LordlyCaliber.exe" }
else {
    & (Join-Path $PSScriptRoot 'write-package-manifest.ps1') -Package $Destination
    Compress-Archive -LiteralPath $Destination -DestinationPath ($Destination + '.zip') -CompressionLevel Fastest
    $zipHash = (Get-FileHash -LiteralPath ($Destination + '.zip') -Algorithm SHA256).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText(($Destination + '.zip.sha256'), "$zipHash  $([IO.Path]::GetFileName($Destination)).zip`n", [Text.UTF8Encoding]::new($false))
    Write-Output "Portable development package: $Destination.zip"
}
