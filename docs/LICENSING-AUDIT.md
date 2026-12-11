# Release licensing and verification

The completed RC3 audit reviewed the source tree, corresponding source (including nested archives), portable editor kit, standalone games and the linked inputs for the distributed editor, player and SDL runtime. Its final review found no outstanding material distribution blocker within this scope. Licensing conclusions depend on the retained upstream terms and attribution. Automated detections alone do not establish permission to use an asset.

## Evidence and scope

| Area | Reviewed result |
| --- | --- |
| Independent scanners | ScanCode Toolkit 33.0.0 reported license expressions for 564 of 839 distinct outer payloads and 3,415 of 3,757 selected nested payloads, with zero file-level errors. askalono 0.5.0 recognized 33 of 666 outer text inputs and 282 of 3,730 nested text inputs. Its whole-document matching differs from ScanCode's fragment detection. A supplementary pass examined the 120 shared LLVM libc headers. |
| Scanner discrepancies | The review traced apparent restriction matches to quoted search terms, scanner documentation, SDL driver constants and PDCLib, and a DENZI reference whose grant was checked against the original notice. Notices, historical commentary and runtime artwork were distinguished. Files without detections were assessed using their origin and applicable terms. |
| MinGW runtime source | Positively selected source for the actual startup objects, linked archive members, headers and build inputs accompanies the release. Inspection excluded disputed Cephes implementations. The corresponding-source archive carries the dependency closure and source distinction in `Dependency-Source/target-runtime-closure.json` and `Dependency-Source/BUILD-DEPENDENCIES.md`. |
| SDL | SDL 3.4.22 was built from reviewed source with the pinned LLVM-MinGW toolchain. Traces cover 268 compilation commands, 591 SDL source/header inputs, three startup objects and 55 runtime archive members. All 1,271 named exports and ordinals matched the SDK reference DLL. No disputed input matched the compiler/linker evidence. [SDL verification receipt](license-audit/sdl-rc3.json) |
| Code and asset notices | The JSON header has separately licensed contributions. The range-v3, UTF-8, zlib iostream and GCC PBDS notices accompany the corresponding source. The selected MinGW source includes the applicable LGPL 2.1 license attachment for headers. Preserve the runtime supplement, original notices and game-specific grants when redistributing. [Notices](license-audit/notices) · [Original and runtime notices](foss/upstream-notices) |
| REUSE | REUSE 6.3.0 found copyright and licensing information for all 497 eligible files in the final source tree under Specification 3.3. The documentation screenshots have their own CC BY-SA 3.0 attribution. The earlier curated RC3 source snapshot passed its check for all 491 eligible files. The prior audit of the accepted source recorded 529/529 eligible Git files and 530/530 public source ZIP files with both copyright and license metadata under REUSE Specification 3.3. The portable, player and combined corresponding-source distributions include separately licensed media, vendor archives and generated data and did not pass a whole-package REUSE lint. Their own notices remain applicable. |
| Component inventory | Syft 1.57.2 and CycloneDX CLI 0.33.1 were used for the accepted inventory and schema validation. The player and portable SBOMs record detected packages. The reviewed 39-component graph adds linked runtimes, build tools, libraries, sources and media; its aggregate is explicitly incomplete. [Player SBOM](sbom/Player.cdx.json) · [Editor kit SBOM](sbom/Portable.cdx.json) · [Reviewed graph](sbom/RC3-reviewed.cdx.json) |
| Source correspondence | An independent offline build from the corresponding source reproduced the three release binaries. The publisher retained their byte hashes and the source needed to reproduce them. [Build instructions and binary hashes](BUILD.md) |

These counts describe the accepted RC3 audit inputs. Public release preparation selected the build inputs and required notices, curated documentation, and removed operational logs and timing metadata. The two Syft SBOMs retain their detected runtime inventory; optional scanner wall-clock timestamps and random document serial numbers have been omitted. The release receipt accompanying the ZIPs identifies the public tree and normalized archives. Original notices, authorship and required dates are preserved. Source and binary build stamps remain usable independently of the new public Git history.

## Repeat the checks

Use Python 3.11 or newer. Place all nine release assets in one directory: the four product ZIPs, `DungeonCraft-Licensing-Evidence.zip`, `DungeonCraft-SBOMs.zip`, `RELEASE-NOTES.md`, `release-artifacts.json` and `SHA256SUMS.txt`. Check out tag `v1.0.0`. From its root, check the archive inventories, member checksums, matching sources, payloads, excluded fingerprints and package recipes. Use a fresh output directory outside the checkout to retain your own reports.

```powershell
python -B scripts/release/verify_public_packages.py --repo . --packages C:\DC\Packages
python -B scripts/release/verify_exclusions.py C:\DC\Packages
reuse --root . lint
python -B scripts/release/verify_header_grants.py C:\DC\Packages\DungeonCraft-FOSS-RC3-Corresponding-Source.zip C:\DC\Results\header-grants.json
```

The reviewed REUSE tool version is 6.3.0. Per-file notices and `REUSE.toml` record single and mixed-license grants. License texts are in `LICENSES`. To repeat the independent scanners, install the versions in the table above, ensure enough disposable disk space for nested extraction and pass the full paths to installed tools. Keep raw output (which can include local paths and timings) in your own results directory. Create `C:\DC\Results` first.

```powershell
python -B scripts/release/scan_release.py --packages C:\DC\Packages --scratch C:\DC\ScanTemp --output C:\DC\Results --scancode C:\Tools\scancode.exe --askalono C:\Tools\askalono.exe
python -B scripts/release/verify_libc_headers.py C:\DC\Packages\DungeonCraft-FOSS-RC3-Corresponding-Source.zip C:\Tools\scancode.exe C:\Tools\askalono.exe C:\DC\Results\libc.json
python -B scripts/release/sbom.py --repo . --packages C:\DC\Packages --syft C:\Tools\syft.exe --validator C:\Tools\cyclonedx.exe --output C:\DC\Results\sbom
```

After an offline build from the selected corresponding-source inputs, inspect the SDK comparison, source membership, actual linker inputs, import/export tables and hash of the local SDL DLL.

```powershell
python -B scripts/license-audit/verify_sdl_build.py C:\DC\Build\sdl-runtime C:\DC\Tools C:\DC\SourcePackage\Dependency-Source\SDL3-3.4.22-Windows-source.tar.gz C:\DC\Results\sdl.json C:\DC\Results\sdl-traces.zip
```

The automated host tests and the maintainer's separately reported manual Sandbox acceptance are documented in the release notes. [Release notes](RELEASE-NOTES.md)
