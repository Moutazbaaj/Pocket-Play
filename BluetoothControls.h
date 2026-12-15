#pragma once

#include "ControllerInput.h"

class Preferences;

namespace BluetoothControls {
constexpr int maxDevices = 5;
enum class State { Off, RestartRequired, Starting, Ready, Scanning, Pairing, Connected, Disconnecting, Error, StartupFailed };
enum class ConnectionEvent : uint8_t { None, Connected, Disconnected, Reconnected, TurnedOff };
struct ConnectionNotice {
  ConnectionEvent event = ConnectionEvent::None;
  char name[25]{};
};
struct Snapshot {
  State state = State::Off;
  const char *status = "Bluetooth is off";
  char devices[maxDevices][25] = {};
  char connected[25] = {};
  uint32_t revision = 0;
  int count = 0;
  bool enabled = false;
};

enum class Startup { Normal, Recovery, Deferred };
void begin(Preferences &preferences, Startup startup = Startup::Normal);
void enableOnRestart();
void disable();
void suspend();
void resume();
void service();
bool scan();
bool pair(int device);
bool disconnect();
Snapshot status();
bool appLinkReady();
ControllerInput takeInput();
ConnectionNotice takeConnectionNotice();
}
