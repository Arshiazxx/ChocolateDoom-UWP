# Xbox Port Status

## Implemented

- Imported upstream Chocolate Doom 3.1.1 at commit `410d96855b5df5410ff591a90efeafa889119224`.
- Added pinned SDL dependencies: SDL2 2.32.10, SDL_mixer 2.8.2, and SDL_net 2.2.0.
- Added `ChocolateDoomXbox` target with an isolated Xbox startup path.
- Added SDL-rendered controller-friendly WAD launcher.
- Added SDL GameController defaults for Xbox builds.
- Added LocalState/WAD IWAD discovery and LocalState save/config/autoload routing.
- Added WinRT LocalState/RoamingState accessors.
- Added UWP toolchain preset, package manifest, assets staging script, and documentation.
- Added fullscreen/aspect-ratio support through the upstream SDL video path; SDL's WinRT renderer selects Direct3D 11.
- Kept SDL_mixer and SDL_net enabled and statically linked for the port.
- Disabled desktop WinMM MIDI paths only for UWP; SDL_mixer Timidity remains
  available for MIDI playback while SDL audio uses the WinRT backend.
- Added Xbox-safe `OutputDebugStringA` plus `LocalState/xbox.log` diagnostics.
- Added friendly launcher error screens for storage, SDL, and renderer startup
  failures.
- Added lifecycle event logging for background/foreground, quit, and shutdown.
- Added explicit controller scan logging and Start-button launcher support.
- Added first-boot deployment instructions in `XBOX_DEPLOYMENT.md`.
- Validated Xbox Dev Mode boot, MSIX installation, app activation, Chocolate
  Doom launch, and WAD discovery from `LocalState/WAD` on hardware.
- Added controller-only launcher navigation with multi-IWAD selection and
  version/build information.
- Ensured `LocalState/Save` is recreated safely at startup.
- Added controller connection/removal/remapping logs and SDL_mixer audio-stage
  diagnostics.
- M10 RC hardening routes engine save games to `LocalState/Save/<iwad>/`, adds
  fatal-error screens with log guidance, renderer mode/FPS diagnostics, and
  release-candidate documentation.

## Validation completed

```powershell
cmake -S . -B build\xbox-desktop-vs -G "NMake Makefiles" -DXBOX_PORT=ON -DXBOX_UWP=OFF -DENABLE_SDL2_MIXER=ON -DENABLE_SDL2_NET=ON
cmake --build build\xbox-desktop-vs --target ChocolateDoomXbox
cmake -S . -B build\xbox-uwp-vs -G "NMake Makefiles" -DCMAKE_TOOLCHAIN_FILE=cmake\XboxUwpToolchain.cmake -DXBOX_PORT=ON -DXBOX_UWP=ON -DENABLE_SDL2_MIXER=ON -DENABLE_SDL2_NET=ON
cmake --build build\xbox-uwp-vs --target ChocolateDoomXbox
powershell -ExecutionPolicy Bypass -File .\xbox\package.ps1 -BuildRoot .\build\xbox-uwp-vs
```

Desktop configure/build: passed. Desktop `ChocolateDoomXbox.exe -version`:
passed and printed `Chocolate Doom 3.1.1`. UWP configure/build: passed for the
WindowsStore 10.0.26100.0 x64 target. The packager, signing, and MakeAppx
unpacking pass. The signed package contains the executable, manifest, branding
assets, MSVC/UWP runtime DLLs, and SDL codec DLLs.

The owner-reported Xbox hardware validation is:

- Xbox Dev Mode deployment: passed.
- MSIX installation: passed.
- Application activation: passed.
- Chocolate Doom launch: passed.
- WAD discovery from `LocalState/WAD`: passed.

Controller input, audio, save persistence, suspend/resume, and standby recovery
remain hardware validation items for the current milestone and are not claimed
as tested by the local build session.

M10 release-candidate package verification: passed. The signed
`build\ChocolateDoomXbox-Release.msix` was unpacked successfully; manifest
references, branding assets, runtime dependencies, codec dependencies, package
signature, and code-integrity metadata all resolved correctly.

## Environment-dependent blockers

The current machine has Visual Studio Community 2026, MSBuild, CMake, and Windows SDK 10.0.26100.0. The checked-in build can be produced locally, but final controller, audio, persistence, suspend/resume, and standby behavior still depends on a Dev Mode console run.

The UWP build required the MSVC compatibility define
`_SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS` for the C++/WinRT
storage helper and completed successfully. SDL emits non-fatal LNK4264 warnings
when its WinRT objects are archived into the static library. The installed
toolset still needs to be exercised on an actual Xbox console, especially for
the manifest entry point, controller events, LocalState access, audio, and
fullscreen behavior.
