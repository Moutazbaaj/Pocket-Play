#pragma once

#include <stddef.h>
#include <stdint.h>

class Preferences;
namespace FirmwareUpdate { struct ImageInfo; }

namespace WifiTransfer {
constexpr size_t maxNameBytes = 32;
constexpr size_t maxPasswordBytes = 63;

struct Destination {
  const char *directory = nullptr;
  size_t maxBytes = 0;
};

using ResolveDestination = Destination (*)(const char *name);

// Load the credentials and consume the one-time transfer boot request.
bool loadSettings(Preferences &preferences);
bool scheduled();
const char *schedule(bool enabled);
const char *saveName(const char *name);
const char *savePassword(const char *password);

// Start an isolated access point. The caller owns the SD card for the session.
const char *begin(ResolveDestination resolve, bool cardReady);
const char *networkName();
const char *password();
const char *address();
enum class UploadPhase { Idle, Receiving, Complete, Failed };
struct UploadStatus {
  char name[239]{};
  size_t written = 0;
  size_t total = 0;
  uint32_t startedAt = 0;
  uint32_t finishedAt = 0;
  uint32_t revision = 0;
  UploadPhase phase = UploadPhase::Idle;
};

enum class FirmwareState : uint8_t { Idle, AwaitingApproval, Declined, Installing, Ready };
struct FirmwareRequest {
  uint32_t id;
  FirmwareState state;
};
enum class Exit { None, Stop, Restart };
enum class HotspotEvent : uint8_t { None, ClientConnected, ClientDisconnected, TurnedOff };

bool active();
bool transferring();
bool clientConnected();
HotspotEvent takeHotspotEvent();
UploadStatus uploadStatus();
void serviceUploads();

FirmwareRequest firmwareRequest();
bool firmwareDetails(FirmwareRequest request, char *name, size_t size, FirmwareUpdate::ImageInfo &info);
bool answerFirmwareUpdate(FirmwareRequest request, bool approve);
int firmwareProgress();
bool reserveLocalUpdate();
void releaseLocalUpdate();
bool claimConsoleRestart();
Exit pollExit();
bool stopIfIdle();
void stop();
}
