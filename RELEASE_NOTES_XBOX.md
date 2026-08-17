# Chocolate Doom Xbox Edition 1.0.0 Release Candidate

## Features

- Xbox Dev Mode UWP/MSIX application with SDL2 WinRT graphics, audio, and
  GameController support.
- Controller-first IWAD launcher with multiple WAD discovery from
  `LocalState/WAD`.
- Persistent configuration under LocalState.
- Persistent save games under `LocalState/Save/<iwad>/`.
- Automatic recreation of missing WAD and Save directories.
- Fullscreen 16:9-friendly rendering with aspect-correct scaling.
- Xbox-friendly startup, renderer, audio, controller, lifecycle, WAD, and
  shutdown logging in `LocalState/xbox.log`.
- Graceful Xbox error screen for startup and fatal engine failures. The screen
  displays the failure and directs the user to the log for details.
- Signed MSIX packaging with the required MSVC/UWP runtime and SDL codec
  dependencies.

## Installation

1. Enable Xbox Dev Mode and open Xbox Device Portal from a browser.
2. Trust the development certificate supplied with the build, such as
   `build/signing/ChocolateDoomXbox-Dev.cer`.
3. Install `ChocolateDoomXbox-Release.msix` from Device Portal's Apps page.
4. Use Device Portal file management to copy a legally obtained IWAD into the
   application's `LocalState/WAD` directory.
5. Launch Chocolate Doom Xbox Edition from the installed-app list.

The package is intended for Xbox Dev Mode sideloading. It is not a retail
Microsoft Store package and does not contain commercial IWAD data.

## Controls

### Launcher

- A: select/launch the highlighted IWAD
- B: back/cancel
- D-pad: move through the detected WAD list
- Start: launch the highlighted IWAD

### Gameplay

- A: confirm/fire according to the active game mapping
- B: back/use according to the active menu/game mapping
- X/Y: game-specific action mappings where supported
- D-pad: menu and directional actions
- Left stick: movement
- Right stick: turning/look where enabled
- Left/right shoulder: weapon cycling
- Triggers: fire/use secondary actions according to the game mapping
- Start: pause/menu
- View/Back: secondary menu action

No keyboard is required on Xbox. Keyboard input remains available for desktop
validation builds.

## Known limitations

- The package is a signed development build for Xbox Dev Mode.
- The development certificate must be trusted on the target console.
- IWAD files must be supplied by the user.
- Final audio, controller, save/reload, suspend/resume, standby, and reconnect
  checks require a physical Xbox run with this exact release-candidate package.
- Optional music codecs remain optional; a missing codec is logged and should
  not prevent the application from starting.
