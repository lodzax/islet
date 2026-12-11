# Islet

[![Build](https://github.com/lodzax/islet/actions/workflows/build.yml/badge.svg)](https://github.com/lodzax/islet/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/lodzax/islet)](https://github.com/lodzax/islet/releases/latest)

A Dynamic Island–style notch for KDE Plasma 6 on Wayland. It sits flush with the top edge
of the screen, like a MacBook notch, and morphs with spring physics to show what's going on.

Native Qt 6 / QML + LayerShellQt. No root needed, about 0% CPU at rest and about 4% while
the music waveform is animating.

Needs Plasma 6.6 or newer and Qt 6.9 or newer: Arch Linux, Manjaro, Fedora 44+, Kubuntu 26.04+.

![Islet expanded: Now Playing, Calendar, Shelf and Transfers tabs](docs/expanded.png)

## What it shows

![Compact activities: resting notch, Now Playing, volume, charging, download progress and finished, track change, notification](docs/activities.png)

| Activity | Trigger | Looks like |
|---|---|---|
| Resting notch | nothing happening | small black notch with concave shoulders |
| Now Playing (compact) | any MPRIS player is playing (Spotify, browsers, VLC, Elisa…) | artwork on the left, waveform tinted with the artwork's colour on the right |
| Track peek | the song changes | artwork, title and artist for ~3 s |
| Volume / brightness / mic / keyboard light | Plasma's OSD fires (keys, applets) | symbol, level bar and percentage |
| OSD text | keyboard layout, Wi-Fi/Bluetooth toggles, power profile… | icon and label |
| Notifications | any app notification (Plasma's Do Not Disturb is respected) | avatar/app icon, title and two lines of body |
| Charging / Fully charged / Low battery | plug in, reaching 100%, dropping to 20/10/5% | label and coloured battery |
| Transfer in progress (compact) | a Dolphin copy/move, KDE Connect transfer, browser download or Persepolis download | kind symbol on the left, progress ring and percentage on the right |
| Transfer finished | one of those completes | "Downloaded / Copied / Transferred" and the file name; click to show it in Dolphin |
| Expanded | hover the island (or `islet --toggle`) | tabs: **Home** (player or clock), **Calendar**, **Shelf**, **Transfers** (while something runs), **Mirror** |

### Expanded tabs

- **Home**: full player with seek bar and controls, or a clock card when nothing plays.
- **Calendar**: a week strip (dots mark busy days, arrows change week) and the selected day's
  agenda. Events come from iCalendar sources, see *Calendars* below.
- **Shelf**: drag files, folders, links or text onto the notch and drop them; they wait on the
  shelf (kept by reference, nothing is copied) until you drag them out into another app.
  Click an item to open it (text is copied to the clipboard), right-click to show it in
  Dolphin, × to remove. If a phone paired with KDE Connect is in reach it appears on the
  right: drop files onto it, or click it to send everything on the shelf.
- **Transfers**: every running job with name, size, speed, time left and a progress bar;
  click a row to show the file.
- **Mirror**: a mirrored webcam preview. The camera is only switched on while this tab is
  visible and is released as soon as the island closes.

## Controls

- **Hover** over the island to expand it; move the pointer away to collapse. Clicking also toggles it.
- **Click a notification** to dismiss it. Hovering pauses its timer.
- **Middle-click** to play/pause.
- **Horizontal scroll** (two-finger swipe) to skip tracks.
- **Click the artwork** in the expanded player to raise the player app.
- `islet --toggle`: expand or collapse. Bind it to a key in *System Settings → Keyboard → Shortcuts → Add New → Command or Script*.
- **Drag** files onto the notch to put them on the shelf.
- `islet --demo charging|full|low|volume|brightness|text|notification|transfer|dropzone`: preview an activity.
- `islet --demo home|calendar|shelf|transfers|mirror`: open a tab.
- `islet --agenda`: print the next two weeks from your calendars (handy to check a calendar loads).
- `islet --snapshot file.png`: save what the island shows as a transparent PNG (for docs and bug reports).
- `islet --quit`

## Configuration

`~/.config/islet/config.json` is created on first run. After editing it, run
`systemctl --user restart islet`.

| Key | Default | Meaning |
|---|---|---|
| `idleWidth`, `idleHeight` | 164, 32 | size of the resting notch (32 = a MacBook notch's height in points) |
| `showIdle` | true | `false` hides the notch completely when nothing is happening |
| `layer` | `"overlay"` | `"top"` lets fullscreen windows cover the island |
| `screen` | `""` | connector name such as `"eDP-1"`; empty means the primary screen |
| `expandOnHover` | true | expand after hovering for `hoverDelay` ms; `false` means click to expand |
| `collapseOnLeave`, `collapseDelay` | true, 90 | collapse this many ms after the pointer leaves |
| `media`, `trackPeek`, `trackPeekDuration` | true, true, 3200 | Now Playing behaviour |
| `osd`, `osdTimeout` | true, 1600 | volume/brightness mirroring |
| `notifications`, `notificationTimeout` | true, 5500 | notification mirroring |
| `respectDoNotDisturb` | true | stay quiet while Plasma's DND is on |
| `ignoredApps` | `[]` | app names whose notifications are not mirrored, e.g. `["Discord"]` |
| `battery`, `lowBatteryLevels` | true, [20,10,5] | power alerts |
| `calendar`, `calendars` | true, `[]` | Calendar tab and its iCalendar sources (see below) |
| `shelf`, `mirror` | true, true | Shelf (and drag-and-drop) and Mirror tabs |
| `transfers`, `downloadDirs` | true, `[]` | transfer progress; folders watched for partial browser downloads (empty = your Downloads folder) |
| `spring`, `damping`, `mass` | 3.4, 0.30, 1 | morph physics; raise `damping` for less bounce |
| `collapseSpring`, `collapseDamping` | 6.5, 0.55 | stiffer physics for closing the expanded island |
| `background` | `"#000000"` | island colour |
| `shadow` | true | soft shadow under the expanded island |
| `use24h` | true | clock format |

### Calendars

Islet reads iCalendar data; it doesn't need Akonadi or an account login.

- Put `.ics` files in `~/.local/share/islet/calendars/` (the Calendar tab links to it when empty).
- Or list sources in `calendars`: file paths, folders of `.ics` files, or `https://` / `webcal://`
  links. Links are refreshed every 30 minutes and cached for offline use. Each entry can also be
  an object such as `{"url": "...", "color": "#ff9f0a"}`.

```json
"calendars": [
    "https://calendar.google.com/calendar/ical/…/basic.ics",
    "~/Documents/timetable.ics"
]
```

For Google Calendar use *Settings → (your calendar) → Integrate calendar → Secret address in
iCal format*. Outlook.com and iCloud have similar "publish/share calendar" links.
Recurring events (RRULE, EXDATE, moved occurrences) and time zones are supported.

## How it works

- **Window**: one transparent layer-shell surface anchored to the top edge with no exclusive
  zone. The Wayland input region is kept equal to the island's current shape, so everything
  around it stays clickable.
- **Media**: talks MPRIS over D-Bus directly and follows the most recently playing player. The
  accent colour comes from a hue histogram of the artwork.
- **OSD**: plasmashell broadcasts `org.kde.osdService.osdProgress` / `osdText` for every
  on-screen display; Islet listens to those signals.
- **Notifications**: Plasma keeps owning `org.freedesktop.Notifications`. Islet becomes a
  read-only D-Bus *monitor* for `Notify` calls (libdbus), so nothing about Plasma's own
  notification handling changes.
- **Battery**: UPower's DisplayDevice.
- **Transfers**: the same D-Bus monitor also watches calls to KDE's job tracker
  (`org.kde.JobViewServer` / `JobViewV2` / `JobViewV3`), which Dolphin, KIO and KDE Connect
  use. Browser downloads are picked up from growing `.crdownload` / `.part` files in the
  Downloads folder; browsers don't expose the total size there, so these show a spinning ring
  until they finish. Installing Plasma Browser Integration (package and browser extension)
  makes Chrome/Brave/Firefox downloads report through KDE's job tracker, with exact percentages.
  Persepolis downloads are read from its download database (read-only).
- **Shelf**: a list of references saved in `~/.local/share/islet/shelf.json`.
- **Phone sending**: KDE Connect's `share` plugin over D-Bus.
- **Mirror**: Qt Multimedia, loaded only when the Mirror tab opens.

Plasma's own OSD, notification and file-transfer popups keep working alongside the island. To show a
given app's notifications only in the island, untick *Show popups* for it under
*System Settings → Notifications → Applications: Configure…*.

## Install

### From a release package

Download the package for your distribution from the
[latest release](https://github.com/lodzax/islet/releases/latest), then:

| Distribution | Command |
|---|---|
| Arch Linux, Manjaro | `sudo pacman -U islet-*-x86_64.pkg.tar.zst` |
| Fedora 44 / 45 | `sudo dnf install ./islet-*.fc44.x86_64.rpm` (or `.fc45`) |
| Kubuntu 26.04 / 26.10 | `sudo apt install ./islet_*_ubuntu26.04_amd64.deb` (or `ubuntu26.10`) |

Packages don't start anything by themselves. Turn Islet on for your user with:

```bash
systemctl --user enable --now islet.service
```

The webcam mirror needs Qt Multimedia (`qt6-multimedia` + `qt6-multimedia-ffmpeg` on Arch;
installed automatically as a recommended package on Fedora and Ubuntu).

The Arch package is built against the Qt version Arch had on release day. If a later Qt
update stops it from starting, rebuild it from source: `cd packaging/arch && makepkg -si`.

To uninstall: `systemctl --user disable --now islet.service`, then remove the `islet`
package with your package manager.

### AppImage

`packaging/appimage/build-appimage.sh` builds `dist/Islet-<version>-x86_64.AppImage` with
this system's Qt, ICU, LayerShellQt and FFmpeg bundled inside, so later Qt updates on the
system don't affect it. It runs on the distribution it was built on and on newer ones. The
script needs the AppImage runtime; its header says where to get it.

```bash
./Islet-1.0.0-x86_64.AppImage --install      # copy to ~/.local/bin, start with Plasma
~/.local/bin/Islet.AppImage --uninstall      # undo (keeps your settings)
```

`--install` uses the same `islet.service` and menu entry names as `install.sh`, so it replaces
a source install. The service runs the AppImage without AppImageLauncher's integration prompt.

### From source

```bash
./install.sh            # builds, installs to ~/.local, enables islet.service
```

Build dependencies (all in Manjaro's repos): `cmake ninja qt6-base qt6-declarative qt6-wayland layer-shell-qt dbus`.
The Mirror tab also needs `qt6-multimedia` and `qt6-multimedia-ffmpeg` at runtime.

On Arch or Manjaro you can build a proper package instead: `cd packaging/arch && makepkg -si`.

To uninstall:

```bash
systemctl --user disable --now islet.service
rm ~/.local/bin/islet ~/.local/share/applications/islet.desktop ~/.config/systemd/user/islet.service
rm -r ~/.config/islet ~/.local/share/islet ~/.cache/islet
```

## Releasing

1. Bump the version in `CMakeLists.txt` (`project(islet VERSION …)`) and `pkgver` in
   `packaging/arch/PKGBUILD`, and commit.
2. Tag and push: `git tag v1.1.0 && git push origin v1.1.0`.

The [Release workflow](.github/workflows/release.yml) builds the Arch, Fedora and Ubuntu
packages, installs each one in a clean container and starts Islet headless to check it loads,
then publishes them with checksums as a GitHub release. It refuses tags that don't match the
version. Running it by hand from the Actions tab does the same without publishing (the
packages are attached to the run). The steps live in [packaging/ci.sh](packaging/ci.sh),
which also runs locally, e.g. `packaging/ci.sh build` on Arch.

## License

MIT, see [LICENSE](LICENSE).
