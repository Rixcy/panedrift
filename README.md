<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset=".github/readme/dusk.webp">
    <img src=".github/readme/day.webp" width="100%" alt="Panedrift. Snap windows anywhere.">
  </picture>
</h1>

<p align="center">
  <strong>Free and open source · 0.1.0</strong> &nbsp;·&nbsp;
  <a href="#arrange-windows">Layouts</a> &nbsp;·&nbsp;
  <a href="#shortcuts">Shortcuts</a> &nbsp;·&nbsp;
  <a href="#install">Install</a> &nbsp;·&nbsp;
  <a href="#build-and-test">Build and test</a> &nbsp;·&nbsp;
  <a href="#release">Release</a>
</p>

**Panedrift** is a native window manager for Windows and macOS. Pick a preset or draw your own layout, then hold <kbd>Shift</kbd> and drag a window by its title bar to snap it into place. Each monitor remembers its layout and spacing. It works offline, with no account.

<p align="center">
  <img src=".github/readme/windows.webp" width="400" alt="Windows 10 and 11 (x64): Gaming layout with chat beside the game and music below it">
  <img src=".github/readme/macos.webp" width="400" alt="macOS 13 and later (Apple silicon and Intel): Streaming layout with chat and controls beside the preview">
</p>

## Arrange windows

Open Panedrift from the Windows system tray or Mac menu bar. Select a display and preview **Everyday**, **Gaming**, **Coding**, **Research** or **Streaming**. Adjust the gap and choose **Apply layout**. The zone labels are suggestions, so you can snap any app into any zone.

Panedrift uses the screen’s shape and scaling to choose the right version of each preset: compact, standard, widescreen, ultrawide, super ultrawide or portrait. On a laptop, **Gaming** makes room for chat beside a windowed game. On a 32:9 monitor, it centres the game between music and chat. The game stays in **zone 1**, so the same shortcut works on both.

<details>
<summary>Draw and save a layout with up to nine zones</summary>

Start with **Blank** or edit a classic layout: Stack, Split, Thirds, Focus or Quarters. Drag in empty space to draw a zone. Drag the zone to move it or pull its lower-right handle to resize it. You can split or remove a selected zone.

Choose **Save as** to name your layout. Each layout holds up to nine non-overlapping zones on a 24 × 12 grid. The preview accounts for the taskbar, menu bar or Dock. Saved layouts and per-display gaps carry over when you upgrade.

</details>

### Shortcuts

Hold <kbd>Shift</kbd> as you drag to reveal the zones. To span several, hold <kbd>Control</kbd> as well and drag across them. Release the mouse to snap, or release <kbd>Shift</kbd> first to cancel.

| Focused window | Windows | macOS |
| --- | --- | --- |
| Snap to a zone | <kbd>Ctrl</kbd> <kbd>Alt</kbd> <kbd>1–9</kbd> | <kbd>Control</kbd> <kbd>Option</kbd> <kbd>1–9</kbd> |
| Restore position | <kbd>Ctrl</kbd> <kbd>Alt</kbd> <kbd>0</kbd> | <kbd>Control</kbd> <kbd>Option</kbd> <kbd>0</kbd> |

<details>
<summary>Watch TextEdit snap across two zones on macOS (7 seconds)</summary>

![Dragging TextEdit across zones 2 and 3 fills the right column while Preview stays on the left](.github/readme/span.webp)

</details>

<details>
<summary>What if a window won’t snap?</summary>

On Mac, allow Panedrift under **System Settings → Privacy & Security → Accessibility**. Check that snapping is on in the tray or menu bar. You can also pause snapping or quit there.

Some full-screen apps, fixed-size panels and elevated Windows processes won’t resize. Other apps enforce a minimum size. If dragging works but a shortcut doesn’t, check whether another utility uses it.

</details>

## Install

Get the Windows installer or Mac app from [GitHub Releases](https://github.com/Rixcy/panedrift/releases/latest), or [build it yourself](#build-and-test).

- **Windows:** run `Panedrift-Setup.exe`. It installs for your account only and doesn’t need administrator rights.
- **macOS:** unzip `Panedrift-mac.zip`, move Panedrift to Applications and open it. Allow Accessibility access when asked, so it can move other apps’ windows.

Panedrift doesn’t check for updates. Quit it before installing a newer version. Your layouts carry over.

### Security warnings

The apps aren’t signed with a paid developer certificate, so your computer will warn you the first time. Only continue if you downloaded Panedrift from this repository.

- **Windows:** choose **More info**, then **Run anyway**. If Smart App Control blocks it, there’s no option to continue for a single app.
- **macOS:** try to open Panedrift once, then go to **System Settings → Privacy & Security** and choose **Open Anyway**. After an update, you may need to remove Panedrift from the Accessibility list and allow it again.

## Build and test

Both desktop apps share a [C++17 layout engine](desktop/core/layout.hpp). Run its tests from the project root:

```sh
mkdir -p build/tests
c++ -std=c++17 -O1 -Wall -Wextra -Werror desktop/tests/core.cpp -o build/tests/core
build/tests/core
```

- For Windows 10/11 (x64), run `./desktop/windows/build.sh` with MinGW-w64 and NSIS 3.11. On Debian 13 install `g++-mingw-w64-x86-64-posix` and `nsis`. See [Windows builds and signing](desktop/windows/README.md).
- For macOS 13+ (Apple silicon and Intel), run `./desktop/mac/build.sh` on a Mac with Xcode and its command-line tools. Launch `build/mac/Panedrift.app`. Without a release identity the script applies an ad hoc signature.
- For the site, run `npm ci`, `npm run check`, `npm test` and `npm run dry-run` in `site/`. The [site guide](site/README.md) covers local previews and deployment.

## Release

Build on each platform and attach `Panedrift-Setup.exe` and `Panedrift-mac.zip` to a GitHub release. Before publishing, check a fresh installation, an upgrade and an uninstall on real hardware. Try two monitors with different scaling, docking, wake and shortcut conflicts.

Signing is optional. If you have certificates, sign before you upload, and never put signing keys in this repository. For Windows, follow [Windows release signing](desktop/windows/README.md#release-signing).

For macOS, install a **Developer ID Application** certificate and [set up a notarisation profile](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution). Set `SIGN_IDENTITY` to the certificate’s identity and `NOTARY_PROFILE` to the Keychain profile name, then run:

```sh
: "${SIGN_IDENTITY:?}" "${NOTARY_PROFILE:?}"
./desktop/mac/build.sh
xcrun notarytool submit build/mac/Panedrift-mac.zip --keychain-profile "$NOTARY_PROFILE" --wait
```

After Apple reports **Accepted**, staple the ticket to the app and recreate the ZIP:

```sh
xcrun stapler staple build/mac/Panedrift.app
xcrun stapler validate build/mac/Panedrift.app
spctl --assess --type execute --verbose build/mac/Panedrift.app
ditto -c -k --keepParent build/mac/Panedrift.app build/mac/Panedrift-mac.zip
```

## Licence

Panedrift is available under the [MIT licence](LICENSE). The fonts keep their own [SIL Open Font Licences](site/public/fonts). The Windows app bundles Geist. The website hosts Geist and Instrument Serif locally. The Windows installer includes the Geist licence alongside the app.
