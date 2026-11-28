# Pocket Play USB Installer

Use the dedicated installer site or download `PocketPlay-USB-Installer.html`. Open it in desktop Chrome or Edge. The downloaded page works offline with a local Pocket Play firmware file. The tool supports a blank reference ESP32-S3 board and USB recovery.

## Install Pocket Play for the first time

1. Download the Pocket Play app image ending in `.ino.bin`.
2. In the installer, choose that file. Review its version and build ID when the image provides them.
3. Confirm the board is an **ESP32-S3-WROOM-1-N16R8** with Pocket Play reference wiring. Connect through USB-to-UART and close Arduino Serial Monitor or any other app holding the port.
4. Choose **Connect board**, select the serial port, then wait for the checks for ESP32-S3, 16 MiB flash, and 8 MiB embedded PSRAM.
5. Choose **Install firmware** and confirm the named file. Keep the board connected while the installer writes and verifies the image. Pocket Play starts after the reset.

The tool supplies and writes the reference bootloader, dual-slot partition table, and OTA boot data alongside the selected app. It leaves full-chip erase off. Use Wi-Fi or microSD for routine updates on a running Pocket Play with compatible slots.

If the browser cannot open the port, close any other program using it and reconnect. If the board fails to respond in download mode, hold **BOOT**, tap **RESET/EN**, release **BOOT**, and reconnect. If your browser blocks Web Serial from a local file, run `python3 -m http.server 8000 --bind 127.0.0.1` from the file's directory and open it through `http://localhost:8000/`.

## Build the offline installer or site

Build the firmware with Arduino-ESP32 3.3.2 and the reference N16R8 settings. Use `boot_app0.bin` from the same core's `tools/partitions/` directory. The Arduino build folder must contain the split and merged images.

```sh
npm ci --ignore-scripts
node build.mjs /path/to/arduino/build /path/to/boot_app0.bin PocketPlay-USB-Installer.html

mkdir -p dist
node build.mjs /path/to/arduino/build /path/to/boot_app0.bin dist/index.html --site
```

The site build places `index.html`, the offline installer, and the separate versioned firmware image in `dist/`. Serve that directory over HTTPS when publishing, with `index.html` as the entry point. The file picker keeps the selected firmware and serial communication in the browser.

The builder verifies that the reference images match the merged build. The browser validates the selected image's board signature, image checksum, and embedded SHA-256, then checks each written region through Espressif's loader. Use an image from a Pocket Play release you trust. The installer bundles dependency license text. [Espressif esptool-js](https://github.com/espressif/esptool-js) · [Chrome Web Serial](https://developer.chrome.com/docs/capabilities/serial/)

## Publish on GitHub Pages

Set the Pages source to **GitHub Actions** in the public repository. Once the stable release is published and the workflow is on the default branch, open **Actions → Deploy USB installer site → Run workflow** and enter the release tag. The workflow deploys the site ZIP from that release and checks that the installer and firmware match the separate downloads. The Pages deployment lists the resulting HTTPS address.
