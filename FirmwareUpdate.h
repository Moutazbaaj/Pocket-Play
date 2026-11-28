#pragma once

#include <stddef.h>
#include <stdint.h>

#define POCKETPLAY_VERSION "1.1.0"

namespace FirmwareUpdate {
inline constexpr char directory[] = "/updates";
inline constexpr size_t maxImageBytes = 3 * 1024 * 1024;
inline constexpr size_t previewBytes = 448;

struct ImageInfo {
  char version[16]{};
  char buildId[25]{};
  char builtAt[21]{};
  char arduinoCore[12]{};
  char idfVersion[32]{};
  size_t size = 0;
};

struct ImagePreview {
  ImageInfo info;
  uint8_t prefix[previewBytes]{};
};

enum class Result { Ready, Unavailable, TooLarge, WrongImage, Interrupted, FlashError };
using Receive = bool (*)(void *context, uint8_t *buffer, size_t count);
using Progress = void (*)(int percent);

bool supportedName(const char *name);
size_t capacity();
const char *buildId();
const char *buildDate();
Result previewImage(size_t length, Receive receive, void *context, ImagePreview &preview);
Result previewFromSd(const char *path, ImagePreview &preview);
// Report whole percentages as flash writes succeed. 100 means the new boot slot is ready.
Result install(const ImagePreview &preview, uint8_t *buffer, size_t bufferSize, Receive receive, void *context,
               Progress progress);
Result installFromSd(const char *path, const ImagePreview &preview, Progress progress);
void verifyBoot(bool healthy);
bool updateNoticePending();
bool acknowledgeUpdate();
}
