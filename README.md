# Omarchy Settings

![Omarchy Settings screenshot](docs/screenshot.png)

A modern, keyboard-first desktop settings application for [Omarchy](https://omarchy.org/), built with C++ and Qt Quick. It follows your active Omarchy theme (light or dark), Hyprland window corner rounding, and display language live.

## Features

- **Wi-Fi & Network** — Toggle Wi-Fi, inspect active interfaces, scan and connect to wireless networks (with password dialog), **run a built-in Internet Speed Test** (download, upload, ping & jitter), **share your Wi-Fi via a scannable QR code** (with masked password reveal & copy), switch DNS presets (Automatic / Cloudflare / Google), pin Wi-Fi bands, and restart Wi-Fi.
- **Bluetooth** — Toggle Bluetooth power and discoverability, connect or disconnect paired devices, and restart BlueZ.
- **Sound** — Adjust output and microphone volume, mute/unmute, switch active PipeWire output and input devices.
- **Display** — View connected displays with Primary/Secondary identifiers, switch display modes (`Single`, `Duplicate`, `Extend`, `Second Only`), pick per-monitor resolution & refresh rate, configure Variable Refresh Rate (VRR), adjust screen brightness, toggle Night Light, scale desktop text size (9–20 px), and set per-monitor scaling and rotation.
- **Appearance** — Live wallpaper preview, theme wallpaper strip, custom image picker (via `xdg-desktop-portal`), wallpaper scaling (`Fill` / `Fit` / `Stretch` / `Center` / `Tile`), **Light / Dark / All theme filter** with color swatch previews, theme installer (GitHub URL, `owner/repo`, or `omarchy theme install` command) & updater, window corners, window transparency, animations, monospace font, and app icon set.
- **Windows & Effects** — Choose default workspace layout (`Tiling`, `Scrolling`, `Floating`), adjust inner/outer gaps, border width, corner radius, active/inactive opacity, inactive dimming, background blur radius & passes, and drop shadows.
- **Desktop & Shell** — Toggle status bar visibility, move the bar and dock, configure dock auto-hide and bar surface style, toggle Fullscreen Desktop, and restart the shell.
- **Notifications & Focus** — Toggle Do Not Disturb, idle screensaver, and crash capture notifications.
- **Power & Battery** — Inspect live battery and AC state, switch power profiles (`Power Saver` / `Balanced` / `Performance`), toggle Stay Awake and suspend, and edit idle screensaver & lock timers atomically.
- **Input & Devices** — Mouse & Touchpad (pointer speed/sensitivity, acceleration `Adaptive`/`Flat`, scroll speed, `Classic`/`Inverted` scroll direction, left-handed mouse, tap-to-click, disable-while-typing, touchpad/touchscreen toggles), Keyboard (XKB layout & variant, key repeat rate/delay, top-row keys), and searchable Hyprland & Omarchy **Keybindings** with an Add Binding dialog.
- **Storage & Processes** — Mounted filesystems with usage bars, memory & swap usage, block devices with removable-drive Mount/Unmount (`udisksctl`), Omarchy snapshot creator, and a live sortable process manager with End Process confirmation.
- **Language & Region** — Switch Omarchy's display language live, reset regional formats, and view time zone and NTP sync status.
- **Apps & Plugins** — Pick default browser, terminal, editor, dictation backend, and coding agent; browse, launch, and remove installed applications; and enable, install from Git, update, clone, reload, or remove Omarchy shell plugins.
- **Users & Accounts** — Manage your user profile picture (`~/.face`, via `xdg-desktop-portal`), display name, login password, fingerprint / FIDO2 / disk encryption security setup, and system user accounts.
- **About** — Device identity, Omarchy & system update checker with release channel switcher (`Stable` / `RC` / `Edge`), firmware updater, one-click Copy System Info, CPU, GPU, memory, storage, kernel, uptime, and confirmed session/boot actions (Lock, Log Out, Reboot, **Reboot to Windows**, **Reboot to BIOS**, Shut Down).

## Keyboard Shortcuts

| Key | Action |
|-----|--------|
| `Up` / `Down` or `K` / `J` | Switch settings category |
| `/` or `Ctrl+F` | Search settings |
| `R` or `Ctrl+R` | Refresh current page |
| `Escape` | Clear search or close dialog |
| `?` or `F1` | Show or hide keyboard shortcuts |
| `Q` or `Ctrl+Q` | Quit |

## Build & Install

Requires `base-devel`, `cmake`, `pkgconf`, `qrencode`, `qt6-base`, `qt6-declarative`, `qt6-svg`, and `qt6-wayland` (most are preinstalled on Omarchy):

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
