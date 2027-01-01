# Omarchy Settings

![Omarchy Settings screenshot](docs/screenshot.png)

A modern, keyboard-first desktop settings application for [Omarchy](https://omarchy.org/), built with C++ and Qt Quick. It follows your active Omarchy theme (light or dark), Hyprland window corner rounding, and display language live.

## Features

- **Wi-Fi & Network** — Toggle Wi-Fi, inspect active interfaces (with IPv4/MAC & one-click Copy IP), scan and connect to wireless networks (auto-connecting saved profiles, password dialog for new networks, and Forget), **run a built-in Internet Speed Test** (download, upload, ping & jitter), **share your Wi-Fi via a scannable QR code** (with masked password reveal & copy), switch DNS presets (Automatic / Cloudflare / Google), pin Wi-Fi bands, and restart Wi-Fi.
- **Bluetooth** — Toggle Bluetooth power and discoverability, connect, disconnect, or forget paired devices, scan and pair nearby devices in-app, and restart BlueZ.
- **Sound** — Adjust output and microphone volume, mute/unmute, switch active PipeWire output and input devices.
- **Display** — View connected displays with Primary/Secondary identifiers, switch display modes (`Single`, `Duplicate`, `Extend`, `Second Only`) with a **15-second safe-apply revert countdown**, pick per-monitor resolution & refresh rate, configure Variable Refresh Rate (VRR), adjust screen brightness, toggle **Night Light with an intensity/warmth slider** (2,000–5,500 K, persisted before activation and applied live when active), scale desktop text size (9–20 px), and set per-monitor fractional scaling and rotation.
- **Appearance** — Live wallpaper preview, theme wallpaper strip, custom image picker (via `xdg-desktop-portal`), wallpaper scaling (`Fill` / `Fit` / `Stretch` / `Center` / `Tile`), **Light / Dark / All theme filter** with color swatch previews, theme installer (GitHub URL, `owner/repo`, or `omarchy theme install` command) & updater, window corners, window transparency, animations, monospace font, and app icon set.
- **Windows & Effects** — Choose default workspace layout (`Tiling`, `Scrolling`, `Floating`), adjust inner/outer gaps, border width, corner radius, active/inactive opacity, inactive dimming, background blur radius & passes, and drop shadows.
- **Desktop & Shell** — Toggle status bar visibility, move the bar and dock, configure dock auto-hide and bar surface style, toggle Fullscreen Desktop, and restart the shell.
- **Notifications & Focus** — Toggle Do Not Disturb, idle screensaver, and crash capture notifications.
- **Power & Battery** — Inspect live battery and AC state, switch power profiles (`Power Saver` / `Balanced` / `Performance`), toggle Stay Awake and suspend, and edit idle screensaver & lock timers atomically.
- **Input & Devices** — Mouse & Touchpad (pointer speed/sensitivity, acceleration `Adaptive`/`Flat`, scroll speed, `Classic`/`Inverted` scroll direction, left-handed mouse, tap-to-click, disable-while-typing, touchpad/touchscreen toggles), Keyboard (XKB layout & variant, key repeat rate/delay, top-row keys), and searchable Hyprland & Omarchy **Keybindings** with interactive shortcut recording and custom binding removal.
- **Storage & Processes** — Mounted filesystems with usage bars, memory & swap usage, block devices with removable-drive Mount/Unmount (`udisksctl`), Omarchy snapshot creator, and a live auto-refreshing sortable process manager with End Process confirmation.
- **Language & Region** — Customize the **Status Bar Clock** live (12-hour / 24-hour, Show Seconds, 6 date & time presets with live preview, custom Qt format string, and vertical bar formats), switch Omarchy's display language live, pick regional formats, choose time zone (searchable), and toggle automatic NTP clock sync.
- **Apps & Plugins** — Pick default browser, terminal, editor, dictation backend, and coding agent; browse, launch, and remove installed applications; and enable, install from Git, update, clone, reload, or remove Omarchy shell plugins.
- **Users & Accounts** — Manage your user profile picture (`~/.face`, via `xdg-desktop-portal`), display name, login password, fingerprint / FIDO2 / disk encryption security setup, and system user accounts.
- **About** — Device identity, Omarchy & system update checker with release channel switcher (`Stable` / `RC` / `Edge`), firmware updater, one-click Copy System Info, CPU, GPU, memory, storage, kernel, uptime, and confirmed session/boot actions (Lock, Log Out, Reboot, **Reboot to Windows**, **Reboot to BIOS**, Shut Down).

## Keyboard Shortcuts

| Key | Action |
|-----|--------|
| Start typing, `/`, or `Ctrl+F` | Search settings & jump to tabs |
| `Up` / `Down` | Switch settings category |
| `Ctrl+1` / `Ctrl+2` / `Ctrl+3` | Switch tabs inside a page |
| `Tab` | Move focus across controls |
| `Ctrl+R` | Refresh current page |
| `Escape` | Clear search or close dialog |
| `?` or `F1` | Show or hide keyboard shortcuts |
| `Ctrl+Q` | Quit |

You can also open or focus a specific page directly from the command line (single-instance):

```bash
settings display
settings clock
settings network
settings keybindings
```

## Build & Install

> **Package status:** Official Omarchy packaging (`omarchy-settings-gui`) is currently pending review in [omacom/omarchy-pkgs#7161](https://github.com/omacom/omarchy-pkgs/pull/7161). Until it merges, you can build and install from source in a few seconds below.

Install the build dependencies (most are preinstalled on Omarchy):

```bash
sudo pacman -S --needed base-devel cmake pkgconf qrencode qt6-base qt6-declarative qt6-svg qt6-wayland
```

Then clone, build, test, and install:

```bash
git clone https://github.com/thegoodkhiid/omarchy-settings.git
cd omarchy-settings
./bin/build
./bin/test
cmake --install build --prefix ~/.local
```

To remove the local user installation later:

```bash
xargs rm < build/install_manifest.txt
```

## Feedback

Found a bug or want a setting added? [Open an issue](https://github.com/thegoodkhiid/omarchy-settings/issues).
