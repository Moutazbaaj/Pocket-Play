// ESPLoader, Transport, and usbProfile are embedded by build.mjs.
const byId = (id) => document.getElementById(id);
const firmwareInput = byId("firmware");
const fileDetails = byId("file-details");
const reference = byId("reference");
const connect = byId("connect");
const install = byId("install");
const disconnect = byId("disconnect");
const status = byId("status");
const progress = byId("progress");
const log = byId("log");
const usable = window.isSecureContext && Boolean(navigator.serial) && Boolean(crypto.subtle);

let selectedFirmware;
let transport;
let loader;
let busy = false;
let validating = false;
let verifiedBoard = false;

function updateButtons() {
  firmwareInput.disabled = !usable || busy || validating;
  reference.disabled = busy || Boolean(transport);
  connect.disabled = !usable || busy || validating || Boolean(transport) ||
    !reference.checked || !selectedFirmware;
  install.disabled = busy || validating || !verifiedBoard || !reference.checked || !selectedFirmware;
  disconnect.disabled = busy || !transport;
}

function append(message) {
  log.textContent = (log.textContent + message).slice(-12000);
  log.scrollTop = log.scrollHeight;
}

const terminal = {
  clean: () => { log.textContent = ""; },
  writeLine: (text) => append(text + "\n"),
  write: append,
};

async function closePort() {
  verifiedBoard = false;
  try {
    const port = transport?.device;
    if (port?.readable || port?.writable) await transport.disconnect();
  } catch (error) {
    append(`Could not close serial port: ${error.message}\n`);
  } finally {
    transport = loader = undefined;
  }
}

function showError(error) {
  status.textContent = error.name === "NotFoundError" ? "No serial port selected." : error.message;
}

async function sha256(bytes) {
  const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
  return Array.from(hash, (byte) => byte.toString(16).padStart(2, "0")).join("");
}

function field(bytes, offset, length) {
  const text = String.fromCharCode(...bytes.subarray(offset, offset + length));
  return text.split("\0", 1)[0].replace(/[^ -~]/g, "?");
}

async function inspectFirmware(file) {
  if (!file.name.toLowerCase().endsWith(".ino.bin")) throw new Error("Choose a Pocket Play app image ending in .ino.bin.");
  if (file.size < 448 || file.size > usbProfile.maxAppBytes || file.size % 4) {
    throw new Error("The selected image must fit the reference 3 MiB app slot.");
  }
  const bytes = new Uint8Array(await file.arrayBuffer());
  const image = new DataView(bytes.buffer);
  const segments = bytes[1];
  const hashStart = bytes.length - 32;
  if (bytes[0] !== 0xe9 || !segments || segments > 16 || image.getUint16(12, true) !== 9 ||
      bytes[23] !== 1 || image.getUint32(32, true) !== 0xabcd5432 ||
      image.getUint32(28, true) < 256 + usbProfile.wiringSignature.length ||
      !usbProfile.wiringSignature.every((value, index) => bytes[288 + index] === value)) {
    throw new Error("Choose a Pocket Play ESP32-S3 app image for the reference wiring.");
  }

  let end = 24;
  let checksum = 0xef;
  for (let i = 0; i < segments; i++) {
    if (end + 8 > hashStart) throw new Error("Incomplete firmware segment header.");
    const length = image.getUint32(end + 4, true);
    const start = end + 8;
    end = start + length;
    if (end > hashStart) throw new Error("Incomplete firmware segment.");
    for (let p = start; p < end; p++) checksum ^= bytes[p];
  }
  const checksumOffset = end | 15;
  if (checksumOffset + 1 !== hashStart || checksum !== bytes[checksumOffset]) {
    throw new Error("The firmware image checksum or length is invalid.");
  }
  const embeddedHash = Array.from(bytes.subarray(hashStart), (byte) => byte.toString(16).padStart(2, "0")).join("");
  if (await sha256(bytes.subarray(0, hashStart)) !== embeddedHash) {
    throw new Error("The firmware image hash is invalid.");
  }

  const hasMetadata = image.getUint32(28, true) >= 368 &&
    field(bytes, 330, 8) === "PPMETA1";
  return {
    bytes,
    name: file.name,
    version: hasMetadata ? field(bytes, 338, 16) : "",
    build: hasMetadata ? field(bytes, 354, 25) : "",
  };
}

if (usable) status.textContent = "Choose your firmware and confirm your board.";
else status.textContent = "Web Serial is unavailable. Open this file in desktop Chrome or Edge and see Connection help.";

firmwareInput.addEventListener("change", async () => {
  if (busy || validating || !usable) return;
  selectedFirmware = undefined;
  progress.hidden = true;
  const file = firmwareInput.files[0];
  if (!file) {
    fileDetails.textContent = "Choose a firmware file to start.";
    updateButtons();
    return;
  }
  validating = true;
  fileDetails.textContent = "Checking the firmware image…";
  updateButtons();
  try {
    selectedFirmware = await inspectFirmware(file);
    const { name, version, build, bytes } = selectedFirmware;
    fileDetails.textContent = [name, version || "Legacy image · version metadata unavailable", build,
      `${bytes.length.toLocaleString()} bytes`].filter(Boolean).join(" · ");
    status.textContent = verifiedBoard ? "Firmware and board checked. Ready to install." :
      "Firmware checked. Confirm your board and connect it.";
  } catch (error) {
    fileDetails.textContent = error.message;
    firmwareInput.value = "";
    status.textContent = "Choose a compatible .ino.bin to continue.";
  } finally {
    validating = false;
    updateButtons();
  }
});

reference.addEventListener("change", updateButtons);
connect.addEventListener("click", async () => {
  if (connect.disabled || !selectedFirmware) return;
  busy = true;
  updateButtons();
  progress.hidden = true;
  status.textContent = "Choose the USB-to-UART serial port.";
  try {
    const port = await navigator.serial.requestPort();
    transport = new Transport(port);
    loader = new ESPLoader({ transport, baudrate: 115200, terminal });
    status.textContent = "Checking chip, flash, and PSRAM…";
    await loader.main();
    if (loader.chip.CHIP_NAME !== "ESP32-S3" || loader.secureDownloadMode) {
      throw new Error("This installer requires an ESP32-S3 with standard USB download mode.");
    }
    const flash = await loader.detectFlashSize();
    const psram = await loader.chip.getPsramCap(loader);
    if (flash !== "16MB" || psram !== 1) {
      throw new Error("This installer requires 16 MiB flash and 8 MiB embedded PSRAM.");
    }
    verifiedBoard = true;
    status.textContent = "ESP32-S3, 16 MiB flash, 8 MiB PSRAM detected. Ready to install.";
  } catch (error) {
    await closePort();
    if (/failed to open serial port/i.test(error.message)) {
      append(`\n${error.message}\n`);
      status.textContent = "Could not open the serial port. Close Arduino Serial Monitor or any app using the port, then reconnect.";
    } else {
      showError(error);
    }
  } finally {
    busy = false;
    updateButtons();
  }
});

disconnect.addEventListener("click", async () => {
  if (disconnect.disabled) return;
  busy = true;
  updateButtons();
  try {
    await loader.after("hard_reset");
  } catch (error) {
    append(`Reset failed: ${error.message}\n`);
  } finally {
    await closePort();
    status.textContent = "Disconnected. Tap RESET/EN if the board is still in download mode.";
    busy = false;
    updateButtons();
  }
});

async function installationImages(image) {
  const images = [];
  for (const part of usbProfile.parts) {
    const data = Uint8Array.from(atob(part.base64), (character) => character.charCodeAt(0));
    if (await sha256(data) !== part.sha256) {
      throw new Error(`The included ${part.name} file is damaged. Download the installer again.`);
    }
    images.push({ data, address: part.address });
  }
  images.push({ data: image.bytes, address: usbProfile.appAddress });
  return images;
}

install.addEventListener("click", async () => {
  if (install.disabled || !selectedFirmware || !verifiedBoard) return;
  const image = selectedFirmware;
  const label = image.version ? `Pocket Play ${image.version}` : image.name;
  const versionLine = image.version ? ` (${label})` : "";
  if (!window.confirm(`Install ${image.name}${versionLine}? This writes the bootloader, partition table, OTA boot data, and firmware to the connected board.`)) return;
  busy = true;
  updateButtons();
  progress.hidden = false;
  progress.max = usbProfile.parts.length + 1;
  progress.value = 0;
  status.textContent = "Verifying the installation files…";
  try {
    const fileArray = await installationImages(image);
    await loader.writeFlash({
      fileArray,
      flashSize: "keep",
      flashMode: "keep",
      flashFreq: "keep",
      eraseAll: false,
      compress: true,
      calculateMD5Hash: (bytes) => SparkMD5.ArrayBuffer.hash(bytes.slice().buffer),
      reportProgress: (index, written, total) => {
        progress.value = index + (total ? written / total : 0);
        status.textContent = `Writing ${usbProfile.parts[index]?.name || "Pocket Play firmware"}…`;
      },
    });
    progress.value = progress.max;
    try {
      await loader.after("hard_reset");
      status.textContent = `${label} installed and verified. The board is restarting.`;
    } catch {
      status.textContent = `${label} installed and verified. Tap RESET/EN to start it.`;
    }
  } catch (error) {
    showError(error);
    append("Reconnect the board in download mode to retry.\n");
  } finally {
    await closePort();
    busy = false;
    updateButtons();
  }
});

updateButtons();
