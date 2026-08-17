# Chocolate Doom Xbox Edition

This tree contains a platform-isolated Xbox Dev Mode port based on upstream Chocolate Doom **3.1.1**. The Doom engine, game logic, renderer, sound system, network code, and SDL-facing interfaces remain upstream. Xbox-specific behavior lives under [`xbox/`](xbox/) and is selected by the `XBOX_PORT`/`XBOX_UWP` CMake options.

## Intended target

- Xbox One Dev Mode and Xbox Series X|S Dev Mode
- Windows Store/UWP application model
- x64 architecture
- Direct3D 11 through SDL2's WinRT backend
- SDL2 audio through the WinRT/WASAPI backend
- SDL GameController input, including Xbox controller mappings
- MSIX packaging for sideloading in Xbox Device Portal

The port does not include commercial IWAD data. Use only WAD files you are legally entitled to use.

## Data locations

The application never writes beside its installed executable. At first launch it creates:

```text
LocalState/WAD/          put doom.wad, doom2.wad, heretic.wad, etc. here
LocalState/Save/         save games (created automatically)
LocalState/              Chocolate Doom configuration files
LocalState/autoload/     optional per-IWAD PWAD/DEH additions
RoamingState/            available for future profile-level settings
```

The launcher lists `.wad` files under `LocalState/WAD`, displays the build
version, and supports multiple IWADs. Xbox controller controls are:

| Control | Action |
| --- | --- |
| A | Confirm / launch / fire according to the active game menu |
| B | Back / cancel / use |
| X | Use/open or fire according to the active game mapping |
| Y | Menu/game action where supported |
| D-pad | Menu navigation and directional actions |
| Left stick | Movement |
| Right stick | Turning/look where enabled |
| Left/right shoulder | Previous/next weapon |
| Start | Pause/menu and launcher launch shortcut |
| View/Back | Secondary menu action |

The launcher itself is controller-only on Xbox: A launches the highlighted IWAD,
B cancels, and the D-pad changes selection. Keyboard arrows, Enter, and Escape
remain available only for desktop validation.

## Configure and build

From the repository root, in a Visual Studio Developer Command Prompt configured
for x64, the checked-in presets can be used on installations where CMake can
discover the Visual Studio generator:

```powershell
cmake --preset xbox-desktop
cmake --build --preset xbox-desktop-release --parallel
```

That build validates the Xbox target with the normal Windows desktop SDL backends. It is useful for compile/link and launcher checks, but it is not an Xbox package.

For the actual UWP configuration:

```powershell
cmake --preset xbox-uwp
cmake --build --preset xbox-uwp-release --parallel
```

The validation workstation used for this port has Visual Studio Community 2026,
which is newer than the Visual Studio generator exposed by the installed CMake.
The equivalent commands that were verified there use CMake's NMake generator:

```powershell
cmd.exe /d /s /c 'call "E:\VS Studio\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake -S . -B build\xbox-desktop-vs -G "NMake Makefiles" -DXBOX_PORT=ON -DXBOX_UWP=OFF -DENABLE_SDL2_MIXER=ON -DENABLE_SDL2_NET=ON'
cmd.exe /d /s /c 'call "E:\VS Studio\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake --build build\xbox-desktop-vs --target ChocolateDoomXbox'
cmd.exe /d /s /c 'call "E:\VS Studio\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake -S . -B build\xbox-uwp-vs -G "NMake Makefiles" -DCMAKE_TOOLCHAIN_FILE=cmake\XboxUwpToolchain.cmake -DXBOX_PORT=ON -DXBOX_UWP=ON -DENABLE_SDL2_MIXER=ON -DENABLE_SDL2_NET=ON'
cmd.exe /d /s /c 'call "E:\VS Studio\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 && cmake --build build\xbox-uwp-vs --target ChocolateDoomXbox'
```

The UWP preset requires a Visual Studio installation with the C++ UWP/Windows Store workload and the Xbox-capable Windows SDK. The project uses SDL2 `release-2.32.10`, SDL_mixer `release-2.8.2`, and SDL_net `release-2.2.0`, pinned under `third_party/`.

To stage an unsigned MSIX after a successful UWP build:

```powershell
powershell -ExecutionPolicy Bypass -File .\xbox\package.ps1 -BuildRoot .\build\xbox-uwp-vs
```

Use a trusted development certificate in Visual Studio or `signtool` before
installing the MSIX through Xbox Device Portal. For this workspace, install
the development `.cer` from `build/signing/` in the Xbox Dev Mode certificate
store before installing the MSIX.

Open Device Portal in a browser, use its Apps page to install the signed MSIX,
and launch the application from the installed-app list. Use Device Portal's
file-management page to copy legally obtained IWAD files into `LocalState/WAD`.
The launcher rediscovers them on the next start.

The Xbox log is written to `LocalState/xbox.log` and includes startup, WAD
discovery, controller connection/removal, renderer, audio, lifecycle, and
shutdown events.

## Porting notes

- SDL's WinRT non-XAML entry point is compiled into the UWP target because SDL2 intentionally does not provide `SDL2main` for Windows Store builds.
- `xbox_storage.cpp` uses `Windows::Storage::ApplicationData` for LocalState and RoamingState when compiled as UWP; desktop validation falls back to SDL's preference path.
- The upstream IWAD search path is extended only under `XBOX_UWP`, preserving the normal upstream search behavior for all other builds.
- Xbox defaults enable `use_joystick` and `use_gamepad`; existing Chocolate Doom configuration files can still override them.
- The UWP target omits desktop WinMM MIDI and uses SDL_mixer's software Timidity path for MIDI playback; SDL sound output remains on SDL's WinRT/WASAPI path.

## Known limitations

- This is an Xbox Dev Mode sideload, not a retail Microsoft Store package.
- IWAD files are intentionally not included and must be supplied by the user.
- Suspend/resume, standby recovery, and controller reconnect behavior should be
  retested after Xbox OS or SDL updates.
