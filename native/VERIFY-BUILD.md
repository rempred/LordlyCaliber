# Verify a Lordly Caliber build

Download `LordlyCaliber-main-COMMIT-windows-x64.zip` from Actions or a release.
Extract it once, open the `LordlyCaliber-main-COMMIT-windows-x64` folder, and run
`LordlyCaliber.exe`. The download contains the application files directly.

The matching `.zip.sha256` and combined `attestations.jsonl` are separate release
assets, or are available in the same Actions run's `verification-files` artifact.
The ZIP checksum is also displayed in the run summary. Verification files are
optional for running the editor; online signature verification needs only the
application ZIP and the [GitHub CLI](https://cli.github.com/).

## Check the download

In PowerShell, replace the filename below with the downloaded ZIP's name:

```powershell
$zip = 'LordlyCaliber-main-COMMIT-windows-x64.zip'
$expected = ((Get-Content -LiteralPath "$zip.sha256" -Raw).Trim() -split '\s+')[0]
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $expected) {
    throw 'Download checksum mismatch'
}
```

A checksum detects a changed download. Verify the signed origin of the ZIP you
downloaded with the GitHub CLI:

```powershell
gh attestation verify $zip --repo rempred/LordlyCaliber --source-ref refs/heads/main --signer-workflow rempred/LordlyCaliber/.github/workflows/windows-release.yml --deny-self-hosted-runners
```

The command must succeed and identify the intended Main commit. Add
`--source-digest FULL_COMMIT_SHA` to require a specific commit. To use the
downloaded attestation bundle, append `--bundle attestations.jsonl`; the CLI can
still require network access for its trust material. This is not an offline
verification procedure.

After extracting the portable ZIP, the same command also works with the path to
`LordlyCaliber.exe`, `LordlyCaliber-cli.exe` or `FILES.sha256` as its file argument.
Those files are attested before upload; their bundle is included beside the
application folder. The combined bundle from `verification-files` or the release
also covers the completed download ZIP. The ZIP's own attestation is generated
after upload and therefore accompanies the ZIP separately.

`build-info.json` records the source commit, workflow run and dependency policy.
`FILES.sha256` lists checksums for every other file inside the package. Those
records are protected by the ZIP attestation; reading metadata alone does not
authenticate a download.

## What the build establishes

GitHub-hosted Windows runners check out the triggering Main commit and compile
the editor and CLI from this repository. The workflow is public and its actions
are pinned to commit IDs. Qt is downloaded from its official archive and checked
against the repository's SHA-256 pins. The N64 export tools are a separately
authenticated, prebuilt third-party dependency; their individual identities,
source revisions, build recipes and patches ship with the package. The entire
GitHub-generated download ZIP, including dependencies, is attested using the
upload action's archive digest. Releases use that exact ZIP without repacking it.

The workflow tests ZIP integrity, package completeness and startup with developer
paths removed. It runs the public test suite, with private-ROM cases skipped.
It does not use or publish a game ROM or claim a new emulator playthrough.

Attestations establish build origin and integrity, not freedom from bugs or
independent byte-for-byte reproducibility. GitHub's
[attestation documentation](https://docs.github.com/en/actions/how-tos/secure-your-work/use-artifact-attestations/use-artifact-attestations)
describes the verification model.

## Wave 2.2 local verification

| Input and entry point | Expected result | Observed |
| --- | --- | --- |
| Staged owners via CompilationCacheTests with the US Rev 0 ROM | Check all 38 SHA-256 values and physical slices on every pass. Never include a sibling in the output. | 38 code regions and 9 tables matched. Cold, warm, one damaged file and disabled disk cache produced 23, 0, 1 and 23 builds. |
| Extra members from six real producers | Check the other KMC profile, static BSS and two separately placed read-only tables. | Matched ROM bytes in all four cache modes, including the two -O0 entries. |
| Staged effect inventory and ROM catalog | Retain the 529 historical entries, dispatch fragments and suffix boundaries. | 66 producers, 541 code regions and 9 tables. All 182,656 bytes matched the ROM. 204 siblings excluded. Only the fingerprint changed in the preview binary. |
| SceneRuntimeTests with the original US ROM | Compare sampled frames, class ID pairs and stride boundaries with 05a011be. | All five frame sequences matched. Reveal durations were 263, 258, 289, 291 and 248 ticks. All 65,536 class pairs and 24,582 stride cases matched. |
| MovementTypesTests with a Scout type and flight assignments | Run the exported movement code at the selected member, including the second entry of a shared function group. | Both layouts passed 182 movement cases, 7,056 cycle comparisons and six flight and spline paths. |
| CLI importedTargetRanges and routine checks | Resolve every member by symbol and physical alias. Start class comparison at its own entry. | 4,704 current and 4,795 staged targets matched, including 24 staged IDO targets. Both names ran at RAM `0x8016FF5C` and returned 1 for classes 0x51 and 0x53. |

The five requested suites on the current layout passed 230 checks with zero
failures. EngineTests passed 90, SceneRuntimeTests 80, AgentCliTests 18,
EffectRasterTests 15 and SaveDocumentTests 27. Five checks skipped for
missing private or authored fixtures. The staged suite counts matched for
scenes, CLI, effects and saves. The staged EngineTests run passed 18 checks
including setup and cleanup. Earlier workspace subprocess failures did not
recur in six consecutive save probes per build. Their cause is unresolved.

From the native source directory, point `LORDLY_TEST_ROM` at a local copy of the
unmodified US ROM with a writable sibling `Test ROMs` directory. Set
`LORDLY_N64_TOOLCHAIN` to the authenticated tool directory and `$build` to the
Release output directory. These PowerShell steps use a separate native catalog
root. Run the same test commands
with `LORDLY_STAGE_NATIVE` unset to check the embedded library.

```powershell
$stage = Join-Path $env:TEMP 'lc-wave21-stage'
$env:LORDLY_STAGE_NATIVE = $stage
$decomp = (Resolve-Path '../../OB64 Decomp').Path
node tools/generate-agent-rom-index.cjs --native $stage $decomp
node tools/generate-effect-owners.cjs --native $stage $decomp
node tools/build-accepted-effects.cjs --native $stage $env:LORDLY_N64_TOOLCHAIN "$stage/accepted-effects.bin" --no-cache
node tools/runtime-producers.cjs $stage $env:LORDLY_N64_TOOLCHAIN "$stage/generated/runtime-producers.json"
& "$build/engine_suite_tests.exe" compilation_cache_tests
& "$build/engine_suite_tests.exe" scene_runtime_tests chapterCardRetailFrames retailHostHelpers
& "$build/engine_suite_tests.exe" agent_routine_check_tests retailMemberEntry
& "$build/ui_suite_tests.exe" agent_cli_tests importedTargetRanges
```

For a complete staged build, copy the native sources to an isolated tree.
Replace only the accepted library and the five staged catalogs there. Keep
the other accepted sources, including the hybrid adaptations. Regenerate
the dependent adapters in that copy before configuring.
For merged producers, the generators authenticate the existing standalone
adaptations, recheck their physical regions and update header and symbol
metadata. Keep these adaptation inputs when refreshing the library. The
placement recipe generated by CMake carries ELF metadata and linker assignments.
It requires the exact pinned compiler object before projecting metadata at export.
