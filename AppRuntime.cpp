#include "AppRuntime.h"
#include "AppPackage.h"
#include "AppRadio.h"
#include "BluetoothControls.h"
#include "WifiTransfer.h"
#include "src/lua/lua.hpp"

#include <Arduino.h>
#include <SD.h>
#include <algorithm>
#include <cstring>
#include <esp_heap_caps.h>

namespace {
constexpr size_t heapLimit = 96 * 1024;
constexpr uint32_t frameInterval = 33;
constexpr int hookInterval = 1000;
constexpr int maxHooks = 60;
constexpr int maxDrawPixels = AppSdk::width * AppSdk::height + 12000;
constexpr int maxDrawCalls = 96;
constexpr int maxExtendedTransfers = 384;
lua_State *vm = nullptr;
enum class Callback { Init, Update, Draw };
int callbacks[3];
AppPackage::Info appInfo;
AppSdk::PlayTone playTone = nullptr;
size_t allocated = 0;
uint32_t lastFrame = 0;
uint32_t appStarted = 0;
uint32_t callStarted = 0;
uint32_t lastSave = 0;
uint16_t pendingButtons = 0;
uint16_t pendingReleases = 0;
uint16_t previousHeld = 0;
int hooks = 0;
int drawPixels = 0;
int drawCalls = 0;
int extendedTransfers = 0;
bool savedThisRun = false;
bool accessedStorage = false;
char failure[128]{};

void *allocate(void *, void *pointer, size_t oldSize, size_t size) {
  if (!pointer) oldSize = 0;
  if (!size) {
    heap_caps_free(pointer);
    allocated -= oldSize;
    return nullptr;
  }
  if (size > heapLimit - (allocated - oldSize)) return nullptr;
  void *next = heap_caps_realloc(pointer, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (next) allocated = allocated - oldSize + size;
  return next;
}

void limitExecution(lua_State *lua, lua_Debug *) {
  if (++hooks >= maxHooks || millis() - callStarted > 100) luaL_error(lua, "App exceeded its execution budget");
}

void chargeDraw(lua_State *lua, int pixels) {
  if (++drawCalls > maxDrawCalls || (drawPixels += pixels) > maxDrawPixels) {
    luaL_error(lua, "App exceeded its drawing budget");
  }
}

int number(lua_State *lua, int index, int low, int high) {
  const lua_Integer value = luaL_checkinteger(lua, index);
  luaL_argcheck(lua, value >= low && value <= high, index, "value out of range");
  return int(value);
}

int rgb(lua_State *lua) {
  lua_pushinteger(lua, AppSdk::rgb(number(lua, 1, 0, 255), number(lua, 2, 0, 255), number(lua, 3, 0, 255)));
  return 1;
}

int clear(lua_State *lua) {
  const int color = number(lua, 1, 0, 65535);
  chargeDraw(lua, AppSdk::width * AppSdk::height);
  AppSdk::fill(0, 0, AppSdk::width, AppSdk::height, color);
  return 0;
}

int fill(lua_State *lua) {
  const int x = number(lua, 1, -AppSdk::width, AppSdk::width);
  const int y = number(lua, 2, -AppSdk::height, AppSdk::height);
  const int w = number(lua, 3, 1, AppSdk::width);
  const int h = number(lua, 4, 1, AppSdk::height);
  const int color = number(lua, 5, 0, 65535);
  chargeDraw(lua, w * h);
  AppSdk::fill(x, y, w, h, color);
  return 0;
}

int text(lua_State *lua) {
  const int x = number(lua, 1, 0, AppSdk::width - 1);
  const int y = number(lua, 2, 0, AppSdk::height - 1);
  size_t length = 0;
  const char *label = luaL_checklstring(lua, 3, &length);
  luaL_argcheck(lua, length <= 40, 3, "text must be 40 bytes or less");
  const int fg = number(lua, 4, 0, 65535);
  const int bg = number(lua, 5, 0, 65535);
  const int scale = lua_isnoneornil(lua, 6) ? 1 : number(lua, 6, 1, 3);
  chargeDraw(lua, int(length) * 64 * scale * scale);
  AppSdk::text(x, y, label, fg, bg, scale);
  return 0;
}

int sprite(lua_State *lua) {
  const int w = number(lua, 3, 1, 32);
  const int h = number(lua, 4, 1, 32);
  const int x = number(lua, 1, 0, AppSdk::width - w);
  const int y = number(lua, 2, 0, AppSdk::height - h);
  size_t length = 0;
  const auto *pixels = reinterpret_cast<const uint8_t *>(luaL_checklstring(lua, 5, &length));
  luaL_argcheck(lua, length == size_t(w * h * 2), 5, "expected packed little-endian RGB565");
  chargeDraw(lua, w * h);
  uint16_t row[32];
  for (int j = 0; j < h; ++j) {
    for (int i = 0; i < w; ++i, pixels += 2) row[i] = uint16_t(pixels[0]) | (uint16_t(pixels[1]) << 8);
    AppSdk::sprite(x, y + j, w, 1, row);
  }
  return 0;
}

// Cap the internal SPI transactions that one higher-level drawing call can issue.
void chargeTransfers(lua_State *lua, int transfers) {
  if ((extendedTransfers += transfers) > maxExtendedTransfers) {
    luaL_error(lua, "App exceeded its extended drawing budget");
  }
}

int rectangle(lua_State *lua) {
  const int x = number(lua, 1, -AppSdk::width, AppSdk::width);
  const int y = number(lua, 2, -AppSdk::height, AppSdk::height);
  const int w = number(lua, 3, 1, AppSdk::width);
  const int h = number(lua, 4, 1, AppSdk::height);
  const int color = number(lua, 5, 0, 65535);
  chargeDraw(lua, 2 * (w + h));
  chargeTransfers(lua, 4);
  AppSdk::rect(x, y, w, h, color);
  return 0;
}

int line(lua_State *lua) {
  const int x1 = number(lua, 1, 0, AppSdk::width - 1);
  const int y1 = number(lua, 2, 0, AppSdk::height - 1);
  const int x2 = number(lua, 3, 0, AppSdk::width - 1);
  const int y2 = number(lua, 4, 0, AppSdk::height - 1);
  const int color = number(lua, 5, 0, 65535);
  const int pixels = std::max(abs(x2 - x1), abs(y2 - y1)) + 1;
  chargeDraw(lua, pixels);
  chargeTransfers(lua, x1 == x2 || y1 == y2 ? 1 : pixels);
  AppSdk::line(x1, y1, x2, y2, color);
  return 0;
}

int textWidth(lua_State *lua) {
  size_t length = 0;
  luaL_checklstring(lua, 1, &length);
  luaL_argcheck(lua, length <= 40, 1, "text must be 40 bytes or less");
  const int scale = lua_isnoneornil(lua, 2) ? 1 : number(lua, 2, 1, 3);
  lua_pushinteger(lua, length * 8 * scale);
  return 1;
}

int ticks(lua_State *lua) {
  lua_pushinteger(lua, lua_Integer(uint32_t(millis() - appStarted) & 0x7FFFFFFF));
  return 1;
}

int blit(lua_State *lua) {
  const int w = number(lua, 3, 1, 64);
  const int h = number(lua, 4, 1, 64);
  const int x = number(lua, 1, -w, AppSdk::width);
  const int y = number(lua, 2, -h, AppSdk::height);
  size_t length = 0;
  const auto *pixels = reinterpret_cast<const uint8_t *>(luaL_checklstring(lua, 5, &length));
  luaL_argcheck(lua, length == size_t(w * h), 5, "expected one palette index per pixel");
  size_t paletteBytes = 0;
  const auto *palette = reinterpret_cast<const uint8_t *>(luaL_checklstring(lua, 6, &paletteBytes));
  luaL_argcheck(lua, paletteBytes >= 2 && paletteBytes <= 512 && !(paletteBytes & 1), 6,
                "expected packed RGB565 palette");
  const int colors = paletteBytes / 2;
  const int transparent = lua_isnoneornil(lua, 7) ? -1 : number(lua, 7, 0, colors - 1);
  const bool flipX = lua_toboolean(lua, 8);
  const bool flipY = lua_toboolean(lua, 9);
  luaL_argcheck(lua, *std::max_element(pixels, pixels + length) < colors, 5, "palette index out of range");

  const int left = std::max(0, -x);
  const int right = std::min(w, AppSdk::width - x);
  const int top = std::max(0, -y);
  const int bottom = std::min(h, AppSdk::height - y);
  chargeDraw(lua, w * h);
  if (left >= right || top >= bottom) return 0;

  auto indexAt = [&](int column, int row) {
    return pixels[(flipY ? h - 1 - row : row) * w + (flipX ? w - 1 - column : column)];
  };
  int transfers = 0;
  for (int j = top; j < bottom; ++j) {
    bool inSpan = false;
    for (int i = left; i < right; ++i) {
      const bool opaque = indexAt(i, j) != transparent;
      if (opaque && !inSpan) ++transfers;
      inSpan = opaque;
    }
  }
  chargeTransfers(lua, transfers);

  alignas(4) uint16_t row[64];
  for (int j = top; j < bottom; ++j) {
    int start = left;
    int count = 0;
    for (int i = left; i < right; ++i) {
      const int index = indexAt(i, j);
      if (index == transparent) {
        if (count) AppSdk::sprite(x + start, y + j, count, 1, row);
        count = 0;
      } else {
        if (!count) start = i;
        row[count++] = uint16_t(palette[index * 2]) | (uint16_t(palette[index * 2 + 1]) << 8);
      }
    }
    if (count) AppSdk::sprite(x + start, y + j, count, 1, row);
  }
  return 0;
}

size_t saveLimit() {
  return appInfo.sdkVersion == 1 ? AppPackage::maxLegacySave : AppPackage::maxSave;
}

int tone(lua_State *lua) {
  const int frequency = number(lua, 1, 80, 4000);
  const int duration = number(lua, 2, 10, 250);
  lua_pushboolean(lua, playTone && playTone(frequency, duration));
  return 1;
}

int save(lua_State *lua) {
  size_t length = 0;
  const char *data = luaL_checklstring(lua, 1, &length);
  luaL_argcheck(lua, length <= saveLimit(), 1, "save exceeds the package SDK limit");
  const uint32_t now = millis();
  const bool allowed = !accessedStorage && (!savedThisRun || now - lastSave >= 1000);
  accessedStorage = true;
  if (allowed) {
    lastSave = now;
    savedThisRun = true;
  }
  lua_pushboolean(lua, allowed && AppPackage::save(appInfo.id, data, length));
  return 1;
}

int load(lua_State *lua) {
  char data[AppPackage::maxSave];
  const int length = accessedStorage ? -1 : AppPackage::load(appInfo.id, data, saveLimit());
  accessedStorage = true;
  if (length < 0) lua_pushnil(lua);
  else lua_pushlstring(lua, data, length);
  return 1;
}

int netOpen(lua_State *lua) {
  const char *requested = luaL_checkstring(lua, 1);
  auto mode = AppRadio::Mode::Closed;
  if (!strcmp(requested, "wifi") && WifiTransfer::active()) mode = AppRadio::Mode::Wifi;
  if (!strcmp(requested, "ble") && BluetoothControls::appLinkReady()) mode = AppRadio::Mode::Ble;
  if (mode == AppRadio::Mode::Closed) {
    lua_pushnil(lua);
    return 1;
  }
  char code[AppRadio::codeLength + 1];
  snprintf(code, sizeof(code), "%06lu", static_cast<unsigned long>(AppRadio::open(mode)));
  lua_pushstring(lua, code);
  return 1;
}

int netClose(lua_State *) {
  AppRadio::close();
  return 0;
}

int netStatus(lua_State *lua) {
  const auto state = AppRadio::status();
  const bool wifi = WifiTransfer::active();
  const bool ble = BluetoothControls::appLinkReady();
  const bool wifiLink = wifi && state.mode == AppRadio::Mode::Wifi;
  const bool bleLink = ble && state.mode == AppRadio::Mode::Ble;
  lua_pushstring(lua, wifiLink ? "wifi" : bleLink ? "ble" : "closed");
  lua_pushboolean(lua, wifiLink ? WifiTransfer::clientConnected() && state.peer : bleLink && state.peer);
  lua_pushboolean(lua, wifi);
  lua_pushboolean(lua, ble);
  return 4;
}

int netController(lua_State *lua) {
  const auto controller = BluetoothControls::status();
  if (controller.state == BluetoothControls::State::Connected) lua_pushstring(lua, controller.connected);
  else lua_pushnil(lua);
  return 1;
}

int netSend(lua_State *lua) {
  size_t length = 0;
  const char *message = luaL_checklstring(lua, 1, &length);
  luaL_argcheck(lua, length > 0 && length <= AppRadio::maxMessage, 1, "expected 1 to 20 bytes");
  lua_pushboolean(lua, AppRadio::publish(message, length));
  return 1;
}

int netReceive(lua_State *lua) {
  char message[AppRadio::maxMessage];
  const size_t length = AppRadio::take(message);
  if (length) lua_pushlstring(lua, message, length);
  else lua_pushnil(lua);
  return 1;
}

int openApi(lua_State *lua) {
  luaL_requiref(lua, "_G", luaopen_base, 0);
  lua_newtable(lua);
  constexpr const char *base[] = {"assert", "error", "ipairs", "next", "pairs", "select", "tonumber", "tostring", "type"};
  for (const char *name : base) {
    lua_getfield(lua, -2, name);
    lua_setfield(lua, -2, name);
  }
  lua_rawseti(lua, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
  lua_pop(lua, 1);
  luaL_requiref(lua, "math", luaopen_math, 1);
  lua_pop(lua, 1);
  constexpr luaL_Reg api[] = {
    {"rgb", rgb}, {"clear", clear}, {"fill", fill}, {"text", text}, {"sprite", sprite},
    {"tone", tone}, {"save", save}, {"load", load}, {nullptr, nullptr},
  };
  luaL_newlib(lua, api);
  if (appInfo.sdkVersion >= 2) {
    constexpr luaL_Reg drawing[] = {
      {"line", line}, {"rect", rectangle}, {"blit", blit}, {"textWidth", textWidth}, {"ticks", ticks},
      {nullptr, nullptr},
    };
    luaL_setfuncs(lua, drawing, 0);
    constexpr luaL_Reg net[] = {
      {"open", netOpen}, {"close", netClose}, {"status", netStatus},
      {"send", netSend}, {"receive", netReceive}, {"controller", netController}, {nullptr, nullptr},
    };
    luaL_newlib(lua, net);
    lua_pushinteger(lua, 1);
    lua_setfield(lua, -2, "version");
    lua_pushinteger(lua, AppRadio::maxMessage);
    lua_setfield(lua, -2, "maxMessage");
    lua_setfield(lua, -2, "net");
  }
  lua_pushinteger(lua, appInfo.sdkVersion);
  lua_setfield(lua, -2, "SDK");
  constexpr struct { const char *key; int value; } constants[] = {
    {"WIDTH", AppSdk::width}, {"HEIGHT", AppSdk::height},
    {"UP", AppSdk::Up}, {"DOWN", AppSdk::Down}, {"LEFT", AppSdk::Left}, {"RIGHT", AppSdk::Right},
    {"A", AppSdk::A}, {"B", AppSdk::B}, {"START", AppSdk::Start}, {"SELECT", AppSdk::Select},
    {"L", AppSdk::L}, {"R", AppSdk::R},
  };
  for (const auto &constant : constants) {
    lua_pushinteger(lua, constant.value);
    lua_setfield(lua, -2, constant.key);
  }
  lua_setglobal(lua, "app");
  return 0;
}

bool check(int status) {
  if (status == LUA_OK) return true;
  const char *message = lua_type(vm, -1) == LUA_TSTRING ? lua_tostring(vm, -1) : nullptr;
  snprintf(failure, sizeof(failure), "%s", message ? message : "App runtime error");
  lua_pop(vm, 1);
  return false;
}

bool call(int args) {
  hooks = drawPixels = drawCalls = extendedTransfers = 0;
  accessedStorage = false;
  callStarted = millis();
  lua_sethook(vm, limitExecution, LUA_MASKCOUNT, hookInterval);
  const int result = lua_pcall(vm, args, 0, 0);
  lua_sethook(vm, nullptr, 0, 0);
  return check(result);
}

int collectCallbacks(lua_State *lua) {
  constexpr const char *names[] = {"init", "update", "draw"};
  for (int i = 0; i < 3; ++i) {
    if (lua_getglobal(lua, names[i]) == LUA_TFUNCTION) {
      callbacks[i] = luaL_ref(lua, LUA_REGISTRYINDEX);
    } else {
      lua_pop(lua, 1);
      callbacks[i] = LUA_NOREF;
    }
  }
  if (callbacks[int(Callback::Draw)] == LUA_NOREF) return luaL_error(lua, "Expected a draw(full) function");
  return 0;
}

bool pushCallback(Callback callback) {
  const int ref = callbacks[int(callback)];
  if (ref == LUA_NOREF) return false;
  lua_rawgeti(vm, LUA_REGISTRYINDEX, ref);
  return true;
}

bool draw(bool full) {
  pushCallback(Callback::Draw);
  lua_pushboolean(vm, full);
  return call(1);
}

struct ScriptReader {
  File &file;
  size_t remaining;
  char bytes[256];
  bool interrupted = false;
};

const char *readScript(lua_State *, void *context, size_t *length) {
  auto &source = *static_cast<ScriptReader *>(context);
  *length = 0;
  if (!source.remaining || source.interrupted) return nullptr;
  const size_t count = std::min(source.remaining, sizeof(source.bytes));
  if (source.file.read(reinterpret_cast<uint8_t *>(source.bytes), count) != count) {
    source.interrupted = true;
    return nullptr;
  }
  source.remaining -= count;
  *length = count;
  return source.bytes;
}

bool loadScript(const char *path) {
  File file = SD.open(path, FILE_READ);
  if (!file || file.isDirectory() || !file.size() || file.size() > AppPackage::maxBytes) {
    snprintf(failure, sizeof(failure), "Could not read the app from microSD");
    return false;
  }
  ScriptReader source{file, file.size(), {}};
  const int status = lua_load(vm, readScript, &source, appInfo.id, "t");
  file.close();
  if (source.interrupted) {
    snprintf(failure, sizeof(failure), "App read was interrupted");
    return false;
  }
  return check(status) && call(0);
}
}

bool AppRuntime::start(const char *path, AppSdk::PlayTone toneOutput) {
  stop();
  if (!AppPackage::inspect(path, appInfo)) {
    snprintf(failure, sizeof(failure), "Invalid Pocket Play app");
    return false;
  }
  vm = lua_newstate(allocate, nullptr);
  if (!vm) {
    snprintf(failure, sizeof(failure), "App needs available PSRAM");
    return false;
  }
  playTone = toneOutput;
  savedThisRun = false;
  pendingButtons = pendingReleases = previousHeld = 0;
  appStarted = millis();
  lua_pushcfunction(vm, openApi);
  if (!call(0) || !loadScript(path)) {
    stop();
    return false;
  }
  lua_pushcfunction(vm, collectCallbacks);
  if (!call(0) || (pushCallback(Callback::Init) && !call(0)) || !redraw()) {
    stop();
    return false;
  }
  lastFrame = millis();
  return true;
}

bool AppRuntime::running() { return vm != nullptr; }

bool AppRuntime::tick(uint32_t now, AppSdk::Input input) {
  pendingButtons |= input.pressed;
  pendingReleases |= previousHeld & ~input.held;
  previousHeld = input.held;
  const uint32_t elapsed = now - lastFrame;
  if (elapsed < frameInterval) return true;
  lastFrame = now;
  const uint16_t pressed = pendingButtons;
  const uint16_t released = pendingReleases;
  pendingButtons = pendingReleases = 0;
  if (pushCallback(Callback::Update)) {
    lua_pushinteger(vm, std::min<uint32_t>(elapsed, 100));
    lua_pushinteger(vm, pressed);
    lua_pushinteger(vm, input.held);
    if (appInfo.sdkVersion >= 2) lua_pushinteger(vm, released);
    if (!call(appInfo.sdkVersion >= 2 ? 4 : 3)) return false;
  }
  return draw(false);
}

bool AppRuntime::redraw() {
  AppSdk::fill(0, 0, AppSdk::width, AppSdk::height, 0);
  return draw(true);
}

void AppRuntime::stop() {
  if (vm) {
    AppRadio::close();
    lua_close(vm);
  }
  vm = nullptr;
  playTone = nullptr;
}

const char *AppRuntime::error() { return failure; }
