<p align="center">
  <img src="docs/assets/banner.png" alt="CardputerOS: flash once, apps live on the SD card" width="100%">
</p>

<p align="center">
  <a href="https://github.com/AMasetti/CardputerOS/actions/workflows/build.yml"><img src="https://github.com/AMasetti/CardputerOS/actions/workflows/build.yml/badge.svg" alt="build"></a>
  <a href="https://github.com/AMasetti/CardputerOS/releases/latest"><img src="https://img.shields.io/github/v/release/AMasetti/CardputerOS?color=40e4ff&label=release" alt="latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-Apache--2.0-blue" alt="Apache-2.0"></a>
  <img src="https://img.shields.io/badge/ESP--IDF-5.4-red" alt="ESP-IDF 5.4">
  <img src="https://img.shields.io/badge/chip-ESP32--S3-orange" alt="ESP32-S3">
  <img src="https://img.shields.io/badge/device-M5Stack%20Cardputer%20ADV-1b2030" alt="M5Stack Cardputer ADV">
  <a href="https://github.com/AMasetti/CardputerOS/stargazers"><img src="https://img.shields.io/github/stars/AMasetti/CardputerOS?style=flat&color=40e4ff" alt="stars"></a>
</p>

<p align="center">
  <a href="#flash-the-os-once">Flash</a> ·
  <a href="#apps">Apps</a> ·
  <a href="#writing-an-app">Write an app</a> ·
  <a href="docs/architecture.md">Architecture</a> ·
  <a href="CONTRIBUTING.md">Contribute</a>
</p>

# CardputerOS

A small operating system for the **M5Stack Cardputer ADV** (ESP32-S3, 8 MB flash, no PSRAM).
You flash it **once**. After that, apps are plain ELF files that live on the microSD card and are
installed, updated and launched from the device itself, with no re-flashing and no reboot.

* The OS owns every peripheral: display, keyboard, microSD, WiFi, battery, IMU, speaker/microphone,
  IR LED, GPIO. Apps never touch drivers; they call the OS through a versioned ABI table.
* Apps are loaded into RAM (code into executable RAM, data into normal RAM) by a small ELF loader.
  When an app exits, the OS gets back everything it used: memory, files, sockets, canvases, GPIO.
* Apps keep their **Arduino / M5Cardputer source code unchanged**. The SDK provides drop-in
  `M5Cardputer.h`, `Arduino.h`, `Preferences.h`, `SD.h`, `WiFi.h`, ... that call the OS.
* The OS itself lists releases of this repository on GitHub (tag `<app>-vX.Y.Z`, asset
  `<app>-vX.Y.Z.elf`), downloads apps to `/apps` on the SD card and can update itself over the air
  (tag `os-vX.Y.Z`, asset `os-vX.Y.Z.bin`).

<p align="center">
  <img src="docs/assets/screens/launcher.png" width="24%" alt="Launcher carousel">
  <img src="docs/assets/screens/grid.png" width="24%" alt="Launcher grid">
  <img src="docs/assets/screens/robot-control.png" width="24%" alt="Robot Control">
  <img src="docs/assets/screens/snake.png" width="24%" alt="Snake">
</p>
<p align="center"><sub>Screenshots from the QEMU emulator build.</sub></p>

## Apps

Install any of these from the on-device store (or copy the `.elf` to `/apps/` on the card).

| App | What it does |
|---|---|
| [`meshtastic`](apps/meshtastic) | Meshtastic node with the Cap LoRa-1262: channel chat, direct messages, node list with distance, GPS, relaying. Set up for Argentina (ANZ 915-928 MHz, LongFast) |
| [`meshtastic-ble`](apps/meshtastic-ble) | Headless Meshtastic node for the official iPhone/Android app over Bluetooth: the Cardputer is the radio and GPS, the phone is the screen. Shares identity and nodes with `meshtastic` |
| [`robot-control`](apps/robot-control) | One remote for toy robots and drones: Sphero BB-8, Ollie, R2-D2, R2-Q5, BB-9E, BOLT (BLE), Parrot Rolling Spider (BLE) and Jumping Sumo (WiFi, with live video) |
| [`ble-sentinel`](apps/ble-sentinel) | Passive BLE detector: Remote ID drones, smart glasses, trackers and more, by manufacturer-data signature |
| [`skypointer`](apps/skypointer) | Sky finder: hold the Cardputer like a camera and see stars, constellations, the Sun, the ISS and air traffic where they really are (GPS, UTC time and the IMU) |
| [`wardriving`](apps/wardriving) | Passive-only BLE and LoRa survey with GPS positions (never transmits); CSV and GeoJSON on the card |
| [`mp3-player`](apps/mp3-player) | iPod-style MP3 player with artists, albums, playlists and cover art |
| [`shell-rc`](apps/shell-rc) | BLE control for Shell Motorsport cars |
| [`wiz-rc`](apps/wiz-rc) | WiFi (UDP) remote for WiZ smart lights |
| [`net-scan`](apps/net-scan) | WiFi / LAN scanner: access points (BSSID, vendor, security, PHY), your network, hosts (MAC, vendor, ports) |
| [`led-rc`](apps/led-rc) | Infrared remote for generic RGB LED strips (24 and 44 key remotes) |
| [`tv-b-gone`](apps/tv-b-gone) | Turns TVs off over infrared |
| [`tuner`](apps/tuner) | Microphone tuner with cents meter and guitar/bass tunings |
| [`compass`](apps/compass) | IMU compass with a 3D wind-rose view; with the Cap LoRa-1262, GPS speed/altitude/satellites and bearing and distance to saved points and Meshtastic nodes |
| [`snake`](apps/snake), [`tetrix`](apps/tetrix) | Classic games, built for the 240x135 screen |
| [`ekoparty-badge`](apps/ekoparty-badge) | Conference badge with a QR code |
| [`ram-probe`](apps/ram-probe) | Diagnostic: shows the free heap an app sees |

Apps are written in plain Arduino/M5Cardputer C++ and talk to the hardware only through the OS.

## Roadmap

- [x] ELF loader, app runner, versioned ABI, store and over-the-air OS updates
- [x] Bluetooth LE, TCP/UDP sockets, MP3/JPEG decoding in the OS
- [ ] Tested-on-hardware status for every app (most were validated in the emulator only)
- [ ] OS update rollback and signed releases
- [ ] Shortcuts and intents between apps


## Flash the OS (once)

Download `os-vX.Y.Z-full.bin` from the latest release and write it at address 0:

```bash
pip install esptool
python -m esptool --chip esp32s3 -b 460800 write_flash 0x0 os-vX.Y.Z-full.bin
```

Hold **G0** while plugging in USB if the board does not enter the bootloader by itself.
To build from source instead, see [Build](#build).

## First boot

1. Put a FAT32 microSD card in the Cardputer.
2. Open **+ WiFi**, pick your network and type the password. The OS remembers up to 8 networks (with the router's BSSID): next time open **WiFi > Saved networks** and press Enter to switch back, `d` to forget one.
3. Open **+ App Store**: the OS reads the tags of this repository and offers every app.
   Select one and press Enter: it is downloaded to `/apps/` on the card and shows up in the launcher.
4. Select an app in the launcher and press Enter. **Fn + `** leaves the running app and returns to the launcher.

**Keys, the same in the OS and in every app:**

| Key | Action |
|---|---|
| `;` `.` `,` `/` | up, down, left, right (the arrows printed on the keycaps) |
| Enter | select / confirm |
| `` ` `` (the **Esc** key) | back one level / cancel |
| Tab | next section or tab |
| Space | secondary action (pause, on/off) |
| Del | erase text or the chosen item; it never means "back" |
| **Fn + `** | leave the running app (handled by the OS) |

Screens with text entry use Fn + `;` `.` `,` `/` as arrows, and games and drive controls also accept WASD.

You can also copy `.elf` files to `/apps/` on the card yourself.

**Uninstalling.** In the launcher, highlight an app and press **Del**: after you confirm, its `.elf` is deleted from the card
(its saved data stays, and you can install it again from the store). It also removes files shown as "invalid file".

**PET.** The PET (press `p` anywhere on the launcher, or open System > PET) is Blitz.exe, a little robot that levels up (1 to 30) with what you do on the device: WiFi scans,
host and port checks, banners, BLE and mesh traffic, web requests and app runs. The OS counts those calls itself, so no app
needs changes; each kind of event has a cooldown so a loop cannot farm XP. The screen has the portrait with a phrase that
depends on what you did since the last visit, the counters, and ten chips that open at milestones.

**Talking to Blitz.** In the PET screen press **Enter** to chat with your own [Hermes Agent](https://hermes-agent.nousresearch.com)
through the community [Hermes Gadget](https://github.com/Adolanium/hermes-gadget-sdk) plugin (text only, one WebSocket).
On the computer that runs Hermes install the plugin (`hermes plugins install .../plugin --enable`, then `hermes gateway setup`),
and on the device press `s` in the chat to enter the address (`ws://IP:8765/gadget`, or `wss://name.ts.net/gadget` through Tailscale Funnel)
and the access token if you set one. The first connection prints a pairing command to approve on the Hermes computer.
The device key is generated on the device and stays in its flash.

**Appearance.** In **System > Appearance** pick a theme (Navy, Black, Graphite or Light) and an accent colour (cyan, yellow,
green, orange, red, magenta, blue or white). The top bar of every screen and every app is solid in the accent colour, and
apps built for OS 0.12.0 follow the same colours. The choice applies while you move through it, Enter saves and `` ` `` undoes.

**Sleep.** In **System > Sleep after** pick 1, 2, 5, 10, 15 or 30 minutes (default: off). After that long without
touching the keyboard the device goes into deep sleep (display and radios off); any key or the G0 button wakes it, and
the OS starts again at the launcher. While an app runs the device does **not** sleep, so loggers (wardriving,
a mesh node) are never cut off; turn on **Sleep in apps** to let it sleep there too (the app is closed first). Downloads
and OS updates in the store hold the sleep back. **Sleep now** sleeps immediately.

**Battery.** The percentage uses the same mapping as the stock Cardputer firmware (M5Unified: 0 % at 3.3 V, 100 % at
4.1 V, ADC on GPIO10), smoothed so it does not jump under WiFi/LoRa load; it only rises when the battery is really
charging. Charging is inferred from the voltage (the Cardputer has no charge-status line): the battery icon turns
green and the header shows `+` while charging and `=` when full. It reacts within about 30 s of plugging in USB.

## Repository layout

```
os/        ESP-IDF project (the firmware)
  main/                  boot sequence
  components/cpos_hal/   display (ST7789), keyboard (TCA8418), SD, battery
  components/cpos_core/  ABI table, ELF loader, app runner, canvas engine + fonts, WiFi/IMU/audio/GPIO services
  components/cpos_ui/    launcher, text input, WiFi setup, app store, OS update
sdk/       everything an app needs
  include/cpos/abi.h     the ABI (single source of truth, shared with the OS)
  libc_exports.def       libc/libm functions exported to apps (generates stubs + table)
  shim/                  Arduino / M5Cardputer / SD / WiFi compatibility headers and runtime
  app.ld                 linker script for apps
  tools/build_app.py     builds apps/<name> into dist/<name>-vX.Y.Z.elf
apps/      the apps (one folder each: src/ + app.json)
tools/     font generator
```

## Build

Requirements: ESP-IDF 5.4.x for the OS, and the same toolchain (`xtensa-esp32s3-elf-gcc`) for apps.

```bash
# the firmware
cd os && idf.py set-target esp32s3 && idf.py build

# one app
python3 sdk/tools/build_app.py apps/snake        # -> dist/snake-v0.1.0.elf
```

Copy the `.elf` to `/apps/` on the SD card, or publish a release and install it from the store.

## Writing an app

`apps/<name>/app.json`:

```json
{ "name": "snake", "version": "0.1.0", "perms": ["audio_out"], "stack": 8192 }
```

`perms` lists the services the app is allowed to use (`sd`, `wifi`, `ble`, `audio_out`, `audio_in`,
`imu`, `ir`, `gpio`). The OS shows them before installing and blocks everything else.
`src/main.cpp` is ordinary Arduino-style code (`setup()` / `loop()`) using `M5Cardputer.h`.
Everything the OS needs (name, version, permissions, ABI version) is embedded in the ELF by the build tool.

### Keys and colours

Include `<cpos_keys.h>` for the key scheme above (`keys::nav`, `keys::isBack`, `keys::moveCursor`) instead of mapping
keys by hand. Include `<cpos_theme.h>` (OS 0.12.0, ABI 1.10) to draw the shared top bar with
`cpos::topBar(canvas, height, left, centre, right)` and to read the colours the user chose in **System > Appearance**
with `cpos::theme()`, so the app follows the theme and accent colour. `.claude/scripts/ui-audit.sh` checks both.

### Home screen and icons

The launcher shows apps as a **carousel** or as a **grid of icons**; **Tab** switches between them (the
choice is remembered), the arrow keys (`;` `.` `,` `/`) navigate and Enter opens. Each app carries its own icon inside the ELF (section `.cpos_icon`): a tiny vector drawing (~40 bytes) that the
launcher draws at any size in the theme colors, so it stays crisp in the carousel and in the grid. Put `icon.bin`
next to `app.json` and `build_app.py` embeds it; `python3 tools/gen_icons.py` (needs Pillow) generates the icons
of the bundled apps from the glyph definitions in that script, apps without an icon get a letter tile.

### Intents

Apps can offer small named jobs to the rest of the system (`light.color`, `compass.tilt`, `tv.off_all`): the OS starts
the app without its UI, passes the arguments and gets a value back. Declare them in `app.json`, implement
`on_intent()` and try them from **System > Intents**. See [docs/intents.md](docs/intents.md).

### ABI and versions

`CPOS_ABI_MAJOR` changes when something is removed or changes meaning; `CPOS_ABI_MINOR` when
functions are appended (every table has reserved slots, so adding never moves existing entries).
An app records the minor it needs and the OS refuses apps from another major or a newer minor
with a clear message. Rebuild apps after an ABI major change.

## Releases and the store

CI (`.github/workflows/build.yml`) builds the OS and every app. On a push to `main` or `master`, each app/OS
version that has no release yet gets one: tag `<name>-vX.Y.Z`, asset `<tag>.elf` (apps) or `<tag>.bin`
(OS, plus `<tag>-full.bin` for first-time flashing). Bump `version` in `apps/<name>/app.json`
(or `os/version.txt`) to publish a new version.

## License

Apache-2.0 for the OS and SDK (see `LICENSE`). Third-party code keeps its own license:
QR code generator (MIT, `os/components/cpos_core/third_party/qrcodegen`), BMI270 microcode
(Bosch, BSD-3-Clause), the Helix MP3 decoder (RealNetworks, RPSL/RCSL,
`os/components/cpos_core/third_party/libhelix-mp3`), bitmap fonts generated from DejaVu (free license) and the classic 5x7 font
from Adafruit-GFX (BSD). Each app folder declares its own license when it differs.
