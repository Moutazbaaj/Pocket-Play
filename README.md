# Pocket Play

DIY handheld firmware for the **ESP32-S3**. Play retro games, listen to music, browse photos, and run your own small apps from microSD.

[Downloads](#downloads) · [Player guide](README-USER.md) · [Hardware and wiring](docs/HARDWARE.md) · [Build guide](BUILDING.md) · [Developer notes](#developer-notes)

<img src="docs/images/prototype/front.jpg" alt="Pocket Play perfboard prototype with a color display and red buttons" width="640">

The prototype uses a **150 × 90 mm** perfboard. [Prototype photos and enclosure dimensions](docs/HARDWARE.md#prototype-photos-and-dimensions)

## Downloads

Open the [browser USB installer](https://moutazbaaj.github.io/Pocket-Play/) for a guided first install or recovery. Open the [latest release](https://github.com/Moutazbaaj/Pocket-Play/releases/latest) for firmware, release notes, and checksums. Versioned downloads are also listed under [all releases](https://github.com/Moutazbaaj/Pocket-Play/releases).

| File | Use it for |
| --- | --- |
| `PocketPlay-USB-Installer.html` | Browser installation or recovery over USB. Open the standalone page in desktop Chrome or Edge, then choose the separate firmware file. |
| `PocketPlay-v1.1.0-ESP32S3-N16R8.ino.bin` | App image for the browser USB installer, Wi-Fi update, or microSD update. |
| `PocketPlay-v1.1.0-USB.zip` | Manual first install and recovery with esptool, including split and merged USB images. |
| `PocketPlay-v1.1.0-SDK-Collection.zip` | Five original games and five tools ready to copy to microSD. |
| `PocketPlay-v1.1.0-source.zip` | Matching source, SDK examples, and guides. |
| `PocketPlay-Installer-Site.zip` | Dedicated installer site. Extract it and open `index.html`, or serve the folder over HTTPS. |
| `BUILD-INFO.txt` | Firmware build ID, ESP32 core and settings, and source commit. |
| `SHA256SUMS.txt` | Verify the release downloads. |

## Get started

The reference build uses an **ESP32-S3-WROOM-1-N16R8** with 16 MiB flash and 8 MiB PSRAM, a 320 × 240 ILI9341 display, an SPI microSD reader, and physical buttons. I²S audio and battery monitoring are optional. Confirm your wiring against the [pin map](docs/HARDWARE.md) before flashing.

| Your device | Installation |
| --- | --- |
| New board, a different partition layout, or a console that needs recovery | Use the [browser USB installer](tools/browser-installer/README.md) with a Pocket Play `.ino.bin`, or flash the split USB package over **USB-to-UART**. [Build and flash](BUILDING.md#build-and-upload) · [USB recovery](BUILDING.md#package-firmware-for-usb-and-wi-fi) |
| Pocket Play already running with compatible OTA slots | Select the matching `.ino.bin` under **Firmware update** on the Wi-Fi Transfer page, or copy it to microSD and choose **Settings → About → Update Software**. [Wi-Fi update](README-USER.md#update-firmware-over-wi-fi) · [microSD update](README-USER.md#update-firmware-from-microsd) |

Use a FAT32 microSD card for games, media, and apps. Supply your own game files and Doom IWADs. [Card layout and formats](README-USER.md#set-up-the-microsd-card)

## Features

| Area | What Pocket Play supports |
| --- | --- |
| Cartridge games | Game Boy, Game Boy Color, Game Boy Advance, NES, Sega Master System, Game Gear, and Sega Genesis / Mega Drive |
| Launcher | Grid, Carousel, and List layouts, search within each console, recent games, favorites, and BMP covers |
| Game options | Per-game profiles, display sizing, in-game pause, and three save-state slots |
| Doom | A dedicated launcher for Doom, Ultimate Doom, and Doom II with a compatible IWAD |
| Media | MP3 and PCM WAV with background playback, plus a still-image browser |
| Controls | Physical buttons, compatible USB HID keyboards and gamepads, and compatible Bluetooth LE controllers with named connection notices |
| Transfer | A Home app with the filename, progress, and elapsed time for background Wi-Fi uploads |
| Firmware updates | Wi-Fi or microSD installation with a build preview, local confirmation, and a success screen after reboot |
| Apps and tools | microSD apps, Tile Puzzle, Timing, Snake, clock and countdown, flashlight, light sleep, and battery diagnostics |

GBA and Genesis performance varies by title. Doom uses the handheld's physical controls and the reference 8 MiB PSRAM configuration. [Performance notes](docs/TECHNICAL_REFERENCE.md#measured-gba-performance) · [Doom setup](README-USER.md#play-doom)

In v1.1.0, **Transfer** appears after **Photos** in Grid, Carousel, and List. Press **B** to go Home while an upload continues. The radio icons sit beside the battery, with activity arrows when a Wi-Fi client connects. The banner reports hotspot joins, departures, and shutdown. [Transfer controls](README-USER.md#upload-files-over-wi-fi) · [Bluetooth controls](README-USER.md#pair-a-bluetooth-controller)

Earlier interface previews show the three Home layouts and Display settings. [Launcher layouts](docs/images/ui/launcher-layouts-preview.png) · [Display settings](docs/images/ui/display-settings-preview.png)

## Emulator settings and About

Open **Settings → Emulation** to adjust each console separately. Game Boy Advance and Sega Genesis also have frameskip controls. **Settings → About → About Pocket Play** opens on the installed firmware version and build information. [Player guide](README-USER.md#change-the-display-and-sound) · [Genesis performance](docs/TECHNICAL_REFERENCE.md#genesis-performance-settings)

## SDK games and apps

The collection includes five games with 25 missions and five utility apps. Extract the ZIP, copy the `.ppapp` files from its `apps/` directory to `/apps/` on a FAT32 microSD card, then choose **Applications** on Home. Press **Select** to refresh the list and **Menu** to exit an app. [Download the SDK collection](https://github.com/Moutazbaaj/Pocket-Play/releases/download/v1.1.0/PocketPlay-v1.1.0-SDK-Collection.zip) · [Games, apps, and controls](examples/pocketplay-sdk/collection/README.md)

## Developer notes

Pocket Play SDK 2 runs Lua 5.4 packages directly from microSD. A package is a single UTF-8 `.ppapp` file with a 32 KiB limit. Existing SDK 1 packages retain their original limits and APIs. SDK 2 adds indexed sprites, lines and rectangle outlines, button release events, and up to 1 KiB of save data per app. [SDK reference](docs/APP_SDK.md)

### Build your first package

Save this as `hello.ppapp` with the header lines at the top.

```lua
-- PocketPlay SDK 2
-- Title: Hello Pocket Play

local count, changed = 0, true
local bg = app.rgb(14, 24, 30)
local fg = app.rgb(255, 255, 255)

function update(dt, pressed, held, released)
  if (pressed & app.A) ~= 0 then
    count, changed = count + 1, true
  end
end

function draw(full)
  if full then
    app.clear(bg)
  end
  if full or changed then
    app.fill(16, 24, 288, 24, bg)
    app.text(16, 24, "Press A   Count " .. count, fg, bg)
    changed = false
  end
end
```

Copy it into `/apps/` or install it from the Wi-Fi Transfer page, then open **Hello Pocket Play** under **Applications**. Test input in `update`, redraw the 320 × 224 canvas when `full` is true, and refresh changed areas between those calls. Use `init()` to restore state and save after meaningful changes. The filename identifies the app and its saved record, so keep it stable between versions. [Installation, callbacks, and storage](docs/APP_SDK.md#install-and-launch)

### Connect an app over Wi-Fi or Bluetooth LE

App Link exchanges local messages of up to 20 bytes. On a Wi-Fi boot, use the **App Link** panel on the console’s Transfer page. On a Bluetooth boot, connect to **PP Link** with a BLE GATT client. An app opens the link with `app.net.open("wifi")` or `app.net.open("ble")` and displays the returned six-digit code. Use `app.net.receive()` in the update loop, `app.net.send()` to publish a reply, and `app.net.close()` to end the session. Check for `app.net` when targeting older SDK 2 builds. [App Link API and transport details](docs/APP_SDK.md#sdk-2-app-link)

Open **Mission Timers** and press **Start** to try App Link. Send `1` through `4` to toggle a timer or `?` to read the selected timer’s state. For graphics, start with **Sprite Lab** and then browse **Signal Vault** for a raycast renderer that fits the app’s drawing budget. [Mission Timers example](examples/pocketplay-sdk/collection/apps/mission-timers.ppapp) · [Sprite Lab example](examples/pocketplay-sdk/sprite-lab.ppapp) · [Signal Vault source](examples/pocketplay-sdk/collection/games/signal-vault.ppapp)

## Build and contribute

Open `PocketPlay.ino` in Arduino IDE with **esp32 by Espressif Systems 3.3.2** and the **16M Flash (3MB APP/9.9MB FATFS)** partition scheme. The full guide lists the exact board options and USB and OTA binary formats. [Build options and firmware packaging](BUILDING.md)

Bug reports, hardware testing, emulator improvements, apps, and documentation contributions are welcome. Include the board, firmware version or build ID, and steps to reproduce when reporting an issue. [Contributing](CONTRIBUTING.md) · [Technical reference](docs/TECHNICAL_REFERENCE.md)

## Credits and licenses

Pocket Play is developed by Moutaz Baaj. Original Pocket Play code is licensed under **GPL-2.0-or-later**. The emulator cores, BIOS replacement, libraries, and other third-party work retain their respective licenses. [Project license](LICENSE) · [Third-party notices and credits](THIRD_PARTY_NOTICES.md) · [Moutaz Baaj on GitHub](https://github.com/Moutazbaaj)
