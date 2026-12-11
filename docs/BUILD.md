# Build for Windows

The supported target is x86 Windows. Use a 64-bit Windows build host with PowerShell, `tar.exe` and `curl.exe`. The build script verifies the pinned downloads for LLVM-MinGW 20261202 (Clang 23.1.7, UCRT), CMake 3.31.8, Ninja 1.13.1 and SDL 3.4.22. The editor uses libpng 1.6.37 and zlib 1.1.4. The SDL development package supplies headers and the import library. The production DLL is compiled from SDL source.

From the Git checkout, public source ZIP or the `Source` directory of **DungeonCraft-FOSS-RC3-Corresponding-Source.zip**, run the following in PowerShell.

```powershell
.\scripts\build-foss.ps1
```

Find `DungeonCraftEditorOpen.exe`, `DungeonCraftOpen.exe` and `SDL3.dll` in `bld/foss/bin`. These three files also have the release hashes recorded below. To run the authoring kit you need the configuration and media supplied in the release packages.

## Offline build and assembly

Extract the corresponding-source archive. Its `Dependency-Source` directory supplies SDK inputs, source for the linked target runtime, build recipes and the vendor notices. On a connected host, prepare the pinned tools. Transfer the complete tool directory to an offline Windows machine and keep the extracted archive layout intact. In these examples `C:\DC\Tools` and `C:\DC\Build` are locations you choose.

```powershell
# Run in Source on the connected host.
.\scripts\build-foss.ps1 -PrepareOnly -ToolsRoot C:\DC\Tools

# Run in Source on the offline host.
.\scripts\build-foss.ps1 -Offline -ToolsRoot C:\DC\Tools -DependencyCache ..\Dependency-Source -BuildRoot C:\DC\Build
Get-FileHash C:\DC\Build\bin\*.exe,C:\DC\Build\bin\SDL3.dll -Algorithm SHA256

# Run in the root of the extracted corresponding-source archive with Python 3.11+.
python -B Packaging\reassemble_portable.py C:\DC\Build\bin C:\DC\Packages
```

| Built file | RC3 SHA-256 |
| --- | --- |
| DungeonCraftEditorOpen.exe | `fa9ab6a37aaeddde7941ceaa9469844a17c91a578bd076a8d3e7c3ee8c276d53` |
| DungeonCraftOpen.exe | `63b66ec52634b6109b2f4b76301cbb73ffcb14956eed61c584a2bb7b78282355` |
| SDL3.dll | `60ca56ab31709c5f764ca5fe722be09300f1c3f592679826566144b479e581de` |

The release embeds the build identifiers `6bcc9bf3951165f850c54604747ff2d65b91fb11` (editor) and `88de04775ff7b1a3cd67fb97c960c22fa1ca13b8` (player). They identify the accepted build inputs and are usable without private Git objects. The editor verifies the companion player and runtime before standalone export. Distributors who deliberately ship a changed companion must update the corresponding pins in `src/UAFWinEd/GameExport.cpp` and rebuild the editor. Tag `v1.0.0` identifies the source used for this distribution. The corrected launchers ship with these same accepted engine, editor and SDL3 hashes.

## Verification

Add `-LinkTrace` to the build command when reviewing the linked runtime dependencies. The source snapshot includes a crash probe. The following runs it in a disposable process using the example build locations.

```powershell
& C:\DC\Tools\ninja\ninja.exe -C C:\DC\Build dc-crash-probe
& C:\DC\Tools\cmake\cmake-3.31.8-windows-x86_64\bin\cmake.exe -DPROBE=C:/DC/Build/bin/dc-crash-probe.exe -P tests/foss/crash_probe.cmake
```

For package checks use the exact ZIPs, release receipt and checksum file distributed alongside this tag. [Licensing and package verification](LICENSING-AUDIT.md)
