# Panedrift for Windows 10/11 x64

## Cross-build

Run in `desktop/windows` with Bash, `x86_64-w64-mingw32-g++`, `x86_64-w64-mingw32-windres` and `makensis` (NSIS 3.11 with the `amd64-unicode` stub). Then run:

```sh
./build.sh
```

`../../build/windows` contains the standalone `Panedrift.exe` and `Panedrift-Setup.exe`. The app links the MinGW runtimes statically and imports only Windows system DLLs. No Visual C++ Redistributable is needed.

Setup installs to `%LOCALAPPDATA%\Programs\Panedrift`, adds a Start menu shortcut and registers an uninstaller for the current account. Quit from the tray before updating. Uninstall leaves your layouts in `HKCU\Software\Panedrift`.

## Release signing

Run `build.sh` first. In a Windows SDK command prompt with `signtool.exe`, NSIS 3.11 and the intended code-signing certificate in the Windows certificate store, run from `desktop\windows`:

```bat
signtool.exe sign /a /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 ..\..\build\windows\Panedrift.exe
makensis.exe /WX /DSIGN installer.nsi
signtool.exe verify /pa ..\..\build\windows\Panedrift.exe
signtool.exe verify /pa ..\..\build\windows\Panedrift-Setup.exe
```

`/DSIGN` repackages the signed app and signs the uninstaller and setup. Running `build.sh` again replaces both executables with unsigned builds.

## Smoke test

Apply Gaming to a widescreen display and Coding to a portrait display. Check that the picker shows both choices. With a 5120 × 1440 work area and zero gap, Gaming should centre zone 1 at 2560 × 1440. Click the gap’s plus button four times quickly and check that it reads 4 px. Save a named layout, edit it and relaunch to check that both displays kept their layouts and gaps.

With a normal resizable window, hold **Shift** during a title-bar drag, hold **Ctrl** across two tiles to span, or release Shift to cancel. Try **Ctrl+Alt+1–9** and **Ctrl+Alt+0** to restore. Verify resizing does not snap, and that pausing disables both gestures and shortcuts. Elevated windows, fixed-size windows and apps that enforce minimum dimensions may not fit.
