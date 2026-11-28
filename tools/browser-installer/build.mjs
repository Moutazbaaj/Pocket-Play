import { createHash } from "node:crypto";
import { readFile, writeFile } from "node:fs/promises";
import { createRequire } from "node:module";
import { dirname, join } from "node:path";

const [buildDirectory, bootAppPath, output, mode] = process.argv.slice(2);
if (!buildDirectory || !bootAppPath || !output || (mode && mode !== "--site")) {
  console.error("Usage: node build.mjs ARDUINO_BUILD_DIR BOOT_APP0_BIN OUTPUT.html [--site]");
  process.exit(2);
}

const sha256 = (bytes) => createHash("sha256").update(bytes).digest();
const parts = [
  { name: "Bootloader", address: 0, bytes: await readFile(join(buildDirectory, "PocketPlay.ino.bootloader.bin")), limit: 0x8000 },
  { name: "Partition table", address: 0x8000, bytes: await readFile(join(buildDirectory, "PocketPlay.ino.partitions.bin")), limit: 0x1000 },
  { name: "OTA boot data", address: 0xe000, bytes: await readFile(bootAppPath), limit: 0x2000 },
  { name: "Pocket Play", address: 0x10000, bytes: await readFile(join(buildDirectory, "PocketPlay.ino.bin")), limit: 0x300000 },
];

for (const { name, bytes, limit } of parts) {
  if (!bytes.length || bytes.length > limit || bytes.length % 4) throw new Error(`Invalid size for ${name}`);
}

const [{ bytes: bootloader }, { bytes: partitions }, , { bytes: app }] = parts;
for (const image of [bootloader, app]) {
  if (image[0] !== 0xe9 || image.readUInt16LE(12) !== 9) throw new Error("Expected ESP32-S3 image");
}
if ((bootloader[3] >> 4) !== 4) throw new Error("Expected a 16 MiB bootloader");
if (app.subarray(288, 300).toString() !== "POCKETPLAY-S" ||
    app.subarray(330, 338).toString() !== "PPMETA1\0" ||
    !sha256(app.subarray(0, -32)).equals(app.subarray(-32))) {
  throw new Error("Invalid Pocket Play application image");
}

const slots = new Map();
for (let offset = 0; offset + 32 <= partitions.length; offset += 32) {
  if (partitions.readUInt16LE(offset) !== 0x50aa) break;
  if (partitions[offset + 2] === 0) {
    const address = partitions.readUInt32LE(offset + 4);
    const size = partitions.readUInt32LE(offset + 8);
    slots.set(partitions[offset + 3], { address, size });
  }
}
if (slots.get(16)?.address !== 0x10000 || slots.get(17)?.address !== 0x310000 ||
    slots.get(16)?.size !== 0x300000 || slots.get(17)?.size !== 0x300000) {
  throw new Error("Expected the reference dual 3 MiB app slots");
}

const merged = await readFile(join(buildDirectory, "PocketPlay.ino.merged.bin"));
if (merged.length !== 16 * 1024 * 1024 || parts.some(({ address, bytes }) =>
    !bytes.equals(merged.subarray(address, address + bytes.length)))) {
  throw new Error("The USB images do not match the reference merged build");
}

const version = app.subarray(338, 354).toString().split("\0")[0];
if (!/^\d+\.\d+\.\d+$/.test(version)) throw new Error("Invalid firmware version");
const profile = {
  appAddress: parts[3].address,
  maxAppBytes: parts[3].limit,
  wiringSignature: [...app.subarray(288, 330)],
  parts: parts.slice(0, 3).map(({ name, address, bytes }) => ({
    name,
    address,
    base64: bytes.toString("base64"),
    sha256: sha256(bytes).toString("hex"),
  })),
};

const bundle = await readFile(new URL("./node_modules/esptool-js/bundle.js", import.meta.url));
const moduleUrl = `data:text/javascript;base64,${bundle.toString("base64")}`;
const template = await readFile(new URL("./index.html", import.meta.url), "utf8");
const logic = await readFile(new URL("./installer.mjs", import.meta.url), "utf8");
const md5 = await readFile(new URL("./node_modules/spark-md5/spark-md5.min.js", import.meta.url), "utf8");
const notices = ["esptool-js 0.7.1\n\n" + await readFile(
  new URL("./node_modules/esptool-js/LICENSE", import.meta.url), "utf8"
)];
const fromLoader = createRequire(new URL("./node_modules/esptool-js/bundle.js", import.meta.url));
for (const [name, license] of [["pako", "LICENSE"], ["atob-lite", "LICENSE.md"]]) {
  const packagePath = fromLoader.resolve(`${name}/package.json`);
  const { version } = JSON.parse(await readFile(packagePath, "utf8"));
  const terms = await readFile(join(dirname(packagePath), license), "utf8");
  notices.push(`${name} ${version}\n\n${terms}`);
}
notices.push("spark-md5 3.0.2\n\n" + await readFile(
  new URL("./node_modules/spark-md5/LICENSE", import.meta.url), "utf8"
));

const html = template
  .replace("@@MD5@@", () => md5.replace(/<\/script/gi, "<\\/script"))
  .replace("@@INSTALLER@@", () => [
    `import { ESPLoader, Transport } from ${JSON.stringify(moduleUrl)};`,
    `const usbProfile = ${JSON.stringify(profile)};`,
    logic,
  ].join("\n").replace(/<\/script/gi, "<\\/script"))
  .replace("@@NOTICES@@", () => notices.join("\n\n").replaceAll("&", "&amp;").replaceAll("<", "&lt;"));

if (mode === "--site") {
  const firmwareName = `PocketPlay-v${version}-ESP32S3-N16R8.ino.bin`;
  const offlineName = "PocketPlay-USB-Installer.html";
  const folder = dirname(output);
  await writeFile(join(folder, firmwareName), app);
  await writeFile(join(folder, offlineName), html.replace("@@DOWNLOADS@@", ""));
  await writeFile(output, html.replace("@@DOWNLOADS@@",
    `<p class="downloads"><a href="${firmwareName}" download>Download firmware ${version}</a>` +
    `<a href="${offlineName}" download>Download offline installer</a></p>`));
} else {
  await writeFile(output, html.replace("@@DOWNLOADS@@", ""));
}
console.log(`Built the Pocket Play USB installer at ${output}`);
