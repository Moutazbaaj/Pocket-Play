# Pocket Play app SDK

SDK **2** lets you write small games and tools that run from microSD. Write a Lua source file with the two header lines below and save it with a `.ppapp` extension. A package is one plain-text file of up to **32 KiB**. Existing SDK 1 packages are supported with their original API, 16 KiB file limit, and 256-byte save limit. Its filename is the app ID, using 1–32 lowercase letters, digits, underscores, or hyphens and starting with a letter or digit. The display title accepts up to 32 printable ASCII characters.

```lua
-- PocketPlay SDK 2
-- Title: Hello Pocket Play

local background = app.rgb(14, 24, 30)
local white = app.rgb(255, 255, 255)

function draw(full)
  if full then
    app.clear(background)
    app.text(16, 30, "Hello Pocket Play", white, background, 2)
  end
end
```

Name this file `hello.ppapp`. The two header lines must come first. Use UTF-8 without a byte order mark. Try [Button Lab](../examples/pocketplay-sdk/button-lab.ppapp) for a working example with controls, sound, and a saved count.

## Test applications

- [Sprite Lab](../examples/pocketplay-sdk/sprite-lab.ppapp) moves an indexed sprite, mirrors it when you release A, and uses the SDK 2 drawing helpers.
- [RGB Mixer](../test-applications/rgb-mixer.ppapp) previews RGB colors and saves a swatch.
- [Unit Converter](../test-applications/unit-converter.ppapp) converts temperature, length, and weight.
- [Block Catch](../test-applications/block-catch.ppapp) is a falling-block game with a saved high score.

## Install and launch

- On the Wi-Fi Transfer page, choose a package under **Applications**. **Install application** writes it to `/apps/` on microSD. After the upload succeeds, press **B** in Transfer and launch it under **Applications** on Home.
- **Save to microSD** on the Wi-Fi page stores the package in `/app-install/`. You can also copy it to that folder or to the card root with a card reader. From the console, choose **Settings → About → Install Application** and press **A** on the package. The installer copies it to `/apps/` and keeps the original. Restarting is unnecessary after a console install.
- Press **Menu** to exit a running app. Press **Select** in Applications or Install Application to rescan. The list shows up to 96 packages. To replace a development build, remove its old `.ppapp` from `/apps/` using a card reader, then install the new one under the same ID. The saved record stays with the ID.

## App lifecycle

| Function | When Pocket Play calls it |
| --- | --- |
| `init()` | Optional. Initialize app state and read a saved record. |
| `update(dt, pressed, held[, released])` | Optional. Runs about every 33 ms when time permits. `dt` is elapsed milliseconds capped at 100. `pressed` includes new button presses since the previous update. `held` contains the current buttons. SDK 2 passes `released` for buttons observed going from held to up. |
| `draw(full)` | Required. Called after initialization, after each update, and when the display wakes. Draw the whole view when `full` is true. Redraw only changed areas on other frames. |

The canvas is **320 × 224**. Pocket Play reserves the bottom 16 pixels for its exit hint. Buttons from the handheld, USB HID, and compatible Bluetooth LE controllers share the same masks. Test a new A press with `(pressed & app.A) ~= 0`. The host handles **Menu**.

| API | Behavior |
| --- | --- |
| `app.SDK`, `app.WIDTH`, `app.HEIGHT` | Package SDK version and canvas size. |
| `app.UP`, `app.DOWN`, `app.LEFT`, `app.RIGHT`, `app.A`, `app.B`, `app.START`, `app.SELECT`, `app.L`, `app.R` | Button masks. |
| `app.rgb(r, g, b)` | Converts 0–255 components to RGB565. |
| `app.clear(color)` | Fills the app canvas. |
| `app.fill(x, y, w, h, color)` | Draws a rectangle clipped to the canvas. |
| `app.text(x, y, text, fg, bg[, scale])` | Draws up to 40 bytes of text using the built-in 8 × 8 font, at scale 1–3. Supply the foreground and background colors in RGB565. |
| `app.sprite(x, y, w, h, pixels)` | Draws a sprite up to 32 × 32 inside the canvas. Supply one little-endian RGB565 value per pixel in a Lua string. |
| `app.tone(hz, ms)` | Queues a tone from 80–4000 Hz for 10–250 ms. Returns whether it was queued. Uses **Settings → Sound → Game Sound** and the system volume. Background music yields while an app is open. |
| `app.load()` | Returns the app's single saved record as a string, or `nil`. Read it at startup. |
| `app.save(data)` | Saves up to 1024 bytes with SDK 2, or 256 bytes with SDK 1, to `/app-data/<id>.sav` and returns success. Save after an event. Calls are limited to one save attempt per second and one storage operation per callback. |

### SDK 2 API

| API | Behavior |
| --- | --- |
| `app.rect(x, y, w, h, color)` | Draws a one-pixel outline clipped to the canvas. |
| `app.line(x1, y1, x2, y2, color)` | Draws a one-pixel line between two points inside the canvas. |
| `app.textWidth(text[, scale])` | Returns the pixel width for the built-in fixed-width font. |
| `app.ticks()` | Returns elapsed milliseconds since the app started as a nonnegative 31-bit integer. |
| `app.blit(x, y, w, h, pixels, palette[, transparent, flipX, flipY])` | Draws an indexed sprite up to 64 × 64, clipped at canvas edges. `pixels` is one byte per pixel and `palette` contains 1–256 little-endian RGB565 entries. Index 0 refers to the first palette entry. Pass an optional transparent index or `nil`, then optional booleans for mirroring. |

For example, the first two bytes below select white and the last two select transparent black. The palette is packed as binary bytes using Lua escapes.

```lua
local palette = "\0\0\255\255"
app.blit(10, 20, 2, 2, "\1\1\0\0", palette, 0)
```

Apps use Lua 5.4 syntax, `math`, and the base functions `assert`, `error`, `ipairs`, `next`, `pairs`, `select`, `tonumber`, `tostring`, and `type`. The runtime loads one source app into a Lua heap limited to 96 KiB of PSRAM. Apps use the APIs above for hardware and storage access. Each callback has an execution and drawing budget. An app that fails returns you to Applications. Use Serial Monitor at 115200 baud for the error message.

## Native C++ contributions

For a game bundled in firmware, use [AppSdk.h](../AppSdk.h) for drawing and the common input snapshot. [Native Counter](../examples/pocketplay-sdk/NativeCounter.cpp) demonstrates opening, updating, drawing, and closing a small view. Copy the example and its [header](../examples/pocketplay-sdk/NativeCounter.h) into the sketch folder to adapt them. Register a view in `PocketPlay.ino`, and call it from the Arduino main loop. [SnakeGame.cpp](../SnakeGame.cpp) shows how a bundled game refreshes just the board cells that changed. Build the whole sketch with the reference ESP32 core and settings. [Build guide](../BUILDING.md#build-and-upload)
