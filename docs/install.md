# Installing OpenHellbender

The standalone game runs from your copy of **GAME.POD** and **STARTUP.POD**.
You need a Vulkan graphics driver to play. The setup check works without one.
For the optional host built from the original executable, see [Recompiled edition](recompiled.md).

## Windows package

Use a **64-bit Windows** machine with .NET Framework 4.8 for the setup and launcher.
If you have a package, it already contains the game engine, SDL3, SDL3_ttf, FreeType, libwebp,
fonts, instructions and licenses. It needs no Internet connection, Python or build tools.

Choose one way to play.

| File | How to use it |
| --- | --- |
| `OpenHellbender-Setup.exe` | Open it and choose a writable program folder. The default is `%LOCALAPPDATA%\Programs\OpenHellbender`. |
| `OpenHellbender-Windows-x64.zip` | Extract everything to a writable folder. Open **Play OpenHellbender.exe** for first-run setup in that folder. |
| `OpenHellbender.sha256` | Compare the hashes of the two downloads with `Get-FileHash` in PowerShell. |

The [Windows build workflow](../.github/workflows/installer.yml) makes these files as
an Actions artifact. Select a successful **standalone** job for a commit that includes
this setup. If the only file you have is a source archive, follow [Build on Windows](#build-on-windows).
A local build or an Actions artifact is separate from a tagged release.

### Bring your game files

1. Choose the folder made by the original installation, the mounted CD drive, or a copy of
   its data files. You can also choose `system` directly. **Find automatically** tries
   the installed copy first, then locations near the launcher, Microsoft Games and
   common folders on local drives. [Media.cs](../launcher/windows/Media.cs) lists the locations.
2. A small retail install may contain only `STARTUP.POD`. In that case use **Additional disc folder**
   for the drive or extracted folder with `GAME.POD`. The second box also works for movies.
   Mount a disc image or extract its files first. Setup reads folders.
3. For the installer, select a **separate** empty folder or an existing package to update.
   Choose whether to include movies and shortcuts. Select **Install** (or **Import** in the ZIP).
4. Select **Play**. On later runs open the shortcut or **Play OpenHellbender.exe**.
   [Controls and command-line options](standalone.md#build-and-run) cover the game itself.

Setup copies the two archives to `game\system` and optionally up to 32 named Smacker
movies into `game\system\Story`. Flights that the original has saved (`DATA\*.HEL`) go to `game\data`,
where [Load game](saves.md#from-the-original-game) finds them. One that is there already stays as it is. Expect about 55 MiB for the archives and 340 MiB
with all the movies. Allow room for a temporary copy while installing. It checks the archive directories and the 23 level
entries with the engine's [own reader](../src/standalone/main.c). This detects missing
or malformed indexes. It cannot vouch for every asset in them.
For new movie imports, [setup](../launcher/windows/Install.cs) checks the SMK2 header and that
the listed frames fit in each file. This catches a short copy before installation finishes. The game reads its music
and voices from the player's files. The installer never copies or runs the retail EXE,
the CD's setup, or the Windows 95 DLLs. See [sound](sound.md#in-our-own-program) for
the optional E.V.E. text table.

For scripted installations, run the following from a Windows command prompt or a batch file.
`--quiet` suppresses prompts, shortcuts and launch. The exit status is zero on success.
Omit `--no-movies` to copy movies.

```bat
start "" /wait OpenHellbender-Setup.exe --quiet --game-dir "D:\HELLBEND" --disc-dir "F:\." --install-dir "D:\Games\OpenHellbender" --no-movies
```

### Updates, saves and removal

Close the game and point setup at the same **Install to** folder. If the old files
are present, you can update without the CD. For an unattended update, use just
`--quiet --install-dir "D:\Games\OpenHellbender"`. To add movies to a portable
copy later, open `"Play OpenHellbender.exe" --setup` from its folder.

Keep `OpenHellbender.files` with the program. The [installer](../launcher/windows/Install.cs)
stages files in the destination and checks them before making changes. It refuses
to replace differing data archives or locally changed program files. If a file
is locked during the switch, it attempts to restore the previous files. Close
running copies and retry. If restoration fails, the error gives the backup location.

Settings live in `openhellbender.ini` and [saved flights](saves.md) live in `saves`.
When the folder is read-only, check `%APPDATA%\OpenHellbender`. Neither is in the
package file list. For an older build without the file list, use a fresh folder.
With the game closed, copy over your standalone saves, settings and any `textures`
packs, keeping the old copy until you have loaded a save. To remove a package,
keep your data, saves and settings first, then remove its folder and shortcuts.
There is no system service or machine-wide installation.

### Troubleshooting

- **Missing game data** — from the program folder, run `openhellbender.exe --check-game`.
  Add `--game "D:\HELLBEND"` to check a particular location. It should report
  `23/23 campaign levels`. Both archives must be readable. A partial folder on its
  own cannot start the game.
- **Setup cannot use this folder** — choose a new, writable directory. Avoid a linked
  `game` folder from an old source build. Point the first box at the original files.
- **Movies do not play** — check the optional `Story` folder and the Films setting.
  If setup names an unreadable movie, try another copy or clear **Include movies** to
  play from just the two archives. Run the launcher with `--setup` to add them later.
- **No graphics device** — install a Vulkan-capable driver for your GPU. A successful
  archive check alone says nothing about graphics support.

## Linux

Use Bash, a C11 compiler, CMake 3.20 or newer, Ninja and Git. The build uses SDL3
3.4 or newer and SDL3_ttf 3.2 or newer. If those packages are missing,
[cmake/sdl3.cmake](../cmake/sdl3.cmake) builds the pinned releases and needs the
development headers for your desktop, audio and FreeType. For example, on a system
with Debian-style packages that provide compatible versions, install
`build-essential cmake ninja-build pkg-config git libsdl3-dev libsdl3-ttf-dev libwebp-dev`.

[Remastered movies](films.md#cinematics) use libwebp. The Windows package and
`-DOHB_SDL=build` use a pinned decoder. For an offline build, point
`-DFETCHCONTENT_SOURCE_DIR_OHB_WEBP=/path/to/libwebp-1.6.0` to the unpacked source.
With system SDL, install the libwebp development files or pass `-DOHB_WEBP=build`.
Use `-DOHB_WEBP=system` to require the installed library, or `-DOHB_WEBP=off` to
omit pack support. Original and Enhanced work without it.

```sh
./setup.sh --game-dir "$HOME/HELLBEND"
"../build-standalone-linux/Play OpenHellbender.sh"
```

The [script](../setup.sh) builds outside the checkout and saves the selected path
in `game-folder.txt` beside the Linux launcher. It leaves the archives where they are.
For a split install, put both archives together in a writable data folder outside Git.
Use `--build-dir /path/to/build` to change the destination. Omit `--game-dir`
to build before you have game files. Pass extra CMake options after `--`. Use a
dedicated build folder so setup can manage its launcher and `game-folder.txt`.
The native engine can also be started directly with `--game`.

## Build on Windows

Only the **source build** needs Git, Python 3.10+, Zig 0.17.1, CMake and Ninja,
and the .NET Framework C# compiler for packaging. The first build fetches SDL3,
SDL3_ttf and FreeType. From the repository root run

```bat
Setup.cmd --install-tools
```

`--install-tools` allows pip to install the missing Zig, CMake and Ninja packages.
With those already installed, double-click `Setup.cmd`. To build and test without
running the graphical installer, use an external build directory.

```bat
Setup.cmd --build D:\Builds\OpenHellbender --package-only
py -3 -B tools\test_standalone_data.py D:\Builds\OpenHellbender\openhellbender.exe
py -3 -B tools\test_package_windows.py D:\Builds\OpenHellbender\package
```

[setup_windows.py](../tools/setup_windows.py) calls [build_windows.py](../tools/build_windows.py)
and [package_windows.py](../tools/package_windows.py). By default the build is
`..\build-standalone-windows`. Only the named engine, launcher, file list, instructions and
licenses enter the ZIP. The installer embeds that same ZIP. The tests above run
against made-up POD directories. With the player's files and a graphics device
you can also [fly the whole campaign](../tools/test_own_campaign.py). See the
[release checks](release-checks.md) for controls, saves, movies and network play.

New CMake builds default to `OHB_STANDALONE=ON`. Use a fresh directory or set
that option explicitly when switching an existing cache. Scripts targeting
the original recompiled game should use [the explicit alternatives](recompiled.md).
