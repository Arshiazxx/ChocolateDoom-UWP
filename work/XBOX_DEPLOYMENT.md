# Chocolate Doom Xbox Edition Deployment

This document covers first-boot deployment to an Xbox One or Xbox Series X|S
running Dev Mode. The package produced by `xbox/package.ps1` is unsigned and
must be signed with a development certificate before installation.

## Prerequisites

- Xbox One or Xbox Series X|S with Developer Mode enabled.
- Xbox connected to the same network as the development PC.
- Xbox Device Portal enabled and reachable over HTTPS.
- x64 UWP/MSIX build of `ChocolateDoomXbox`.
- A development certificate trusted by the Xbox.
- A legally obtained Doom-family IWAD.

The manifest publisher is currently:

```text
CN=ChocolateDoomXbox
```

The signing certificate subject must match this publisher identity. If an
organization uses a different certificate subject, change the manifest
publisher before building and package with that matching certificate.

## Build and package

From a Visual Studio Developer Command Prompt configured for x64:

```powershell
cmake --build build\xbox-uwp-vs --target ChocolateDoomXbox
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\xbox\package.ps1 `
  -BuildRoot .\build\xbox-uwp-vs `
  -OutputPath .\build\ChocolateDoomXbox-unsigned.msix
```

The packager expands `$targetnametoken$.exe` to
`ChocolateDoomXbox.exe` in the staged manifest. It also stages the three logo
assets required by the manifest.

## Development certificate

Visual Studio can create and use a development certificate for an MSIX/UWP
project. The certificate must:

1. Have a subject matching the manifest publisher.
2. Be valid for code signing.
3. Be trusted by the Xbox Dev Mode environment.
4. Be available as a `.pfx` when signing from the command line.

The general command-line shape is:

```powershell
signtool sign /fd SHA256 /f .\certs\ChocolateDoomXbox.pfx `
  /p <certificate-password> .\build\ChocolateDoomXbox-unsigned.msix
```

Use the Windows SDK `signtool.exe` that matches the installed SDK. Verify the
result before deployment:

```powershell
signtool verify /pa .\build\ChocolateDoomXbox-unsigned.msix
```

Do not commit the `.pfx` or its password. A self-signed development
certificate is suitable only when its public certificate is explicitly trusted
on the development Xbox.

## Device Portal installation

1. On the Xbox, launch **Xbox Dev Mode** and note the console IP address.
2. From the development PC, open `https://<xbox-ip>:11443`.
3. Accept the development certificate warning for the Device Portal itself
   and sign in with the Xbox Dev Mode credentials.
4. Open the certificate-management area and install the public `.cer` file
   corresponding to the `.pfx` used to sign the MSIX, if the Xbox does not
   already trust it.
5. Open the Apps page and choose **Add** or **Install**.
6. Select the signed `ChocolateDoomXbox.msix` package.
7. Start the installed app from the Apps page.

If Device Portal rejects the package, first confirm that the certificate
publisher and manifest publisher are identical. Also confirm that the package
architecture is x64 and that the manifest targets `Windows.Xbox`.

## WAD installation

1. Launch the app once so it creates its LocalState data directory.
2. In Device Portal, use the File Explorer/storage area to locate the app's
   LocalState directory.
3. Create a directory named `WAD` if it is not already present.
4. Copy one or more IWAD files into `LocalState/WAD/`.

The launcher accepts `.wad` files case-insensitively. The supported first-boot
IWAD names are:

```text
DOOM.WAD
DOOM1.WAD
DOOM2.WAD
TNT.WAD
PLUTONIA.WAD
```

The launcher also displays any other file with a `.wad` extension, while the
engine validates whether it is a usable IWAD after selection. The Xbox app
does not include copyrighted IWAD data.

## First-boot controls

- D-pad Up/Down: select an IWAD.
- A: launch the selected IWAD.
- Start: launch the selected IWAD.
- B: exit the launcher.
- Keyboard Enter/Escape and arrow keys: desktop validation equivalents.

## Runtime logs

The app writes diagnostic output to:

```text
LocalState/xbox.log
```

It also emits the same messages through `OutputDebugStringA` on UWP. The log
records startup, LocalState/RoamingState/WAD paths, WAD directory creation,
SDL/video/renderer initialization, controller discovery, WAD selection, audio
module initialization, error screens, and shutdown.

## Troubleshooting

### The app does not install

- Confirm the package is signed.
- Confirm the signing certificate is trusted on the Xbox.
- Confirm the manifest `Publisher` exactly matches the certificate subject.
- Confirm the package contains `ChocolateDoomXbox.exe` at its root.
- Confirm the package is x64 rather than ARM64 or x86.

### The app installs but does not activate

- Confirm the application executable is `ChocolateDoomXbox.exe`.
- Confirm the package uses the SDL WinRT entry point `SDL2.Core`.
- Rebuild using the Windows Store/UWP toolchain rather than a desktop build.
- Inspect Device Portal application output and the app's `LocalState/xbox.log`.

### The launcher reports no WAD files

- Verify the files are under the installed app's `LocalState/WAD/` directory.
- Verify the extension is `.wad`.
- Confirm the file transfer completed rather than remaining in a temporary upload
  location.
- Relaunch the app after copying the IWAD.

### The controller does not navigate

- Confirm an Xbox controller is connected before launching the app.
- Check `xbox.log` for `controller detected` and the joystick count.
- Reconnect the controller and restart the app so SDL receives the Gamepad-added
  event during initialization.
- Use the D-pad rather than the analog stick for the launcher selection test.

### The screen is blank or the app exits during video startup

- Check `xbox.log` for SDL video, display mode, and renderer errors.
- Confirm the package was built with the Windows Store toolchain and not the
  desktop SDL backend.
- Try the software renderer fallback only as a diagnostic; the normal Xbox path
  requests the SDL WinRT Direct3D renderer.

### Audio is missing

- Check `xbox.log` for the SFX/music module result.
- Confirm the app was not launched with `-nosound` or `-nomusic`.
- Confirm the Xbox audio output is configured and audible outside the app.
- The UWP build excludes desktop WinMM MIDI and uses SDL/WinRT audio plus the
  software Timidity path for MIDI.

## Expected first test sequence

1. Install the signed package.
2. Launch once with no WAD to confirm the friendly storage/empty-library UI.
3. Copy `DOOM2.WAD` to `LocalState/WAD/`.
4. Relaunch and confirm the WAD appears in the list.
5. Press D-pad Down/Up, then A or Start.
6. Confirm the Doom title/gameplay screen appears.
7. Confirm movement, fire, menu navigation, sound, and music.
8. Retrieve `LocalState/xbox.log` after exit and retain it with the Device Portal
   application log for any follow-up debugging.
