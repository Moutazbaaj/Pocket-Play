#include "AppRadio.h"

#include <cstring>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>

namespace {
struct Packet {
  char bytes[AppRadio::maxMessage]{};
  size_t length = 0;
};
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
AppRadio::Mode mode = AppRadio::Mode::Closed;
uint32_t passcode = 0;
uint32_t generation = 0;
bool peer = false;
Packet incoming, outgoing;

void reset(AppRadio::Mode next, uint32_t code) {
  ++generation;
  mode = next;
  passcode = code;
  peer = false;
  incoming.length = outgoing.length = 0;
}
}

uint32_t AppRadio::open(Mode next) {
  const uint32_t code = esp_random() % 1000000;
  portENTER_CRITICAL(&lock);
  reset(next, code);
  portEXIT_CRITICAL(&lock);
  return code;
}

void AppRadio::close() {
  portENTER_CRITICAL(&lock);
  if (mode != Mode::Closed) reset(Mode::Closed, 0);
  portEXIT_CRITICAL(&lock);
}

AppRadio::Link AppRadio::status() {
  portENTER_CRITICAL(&lock);
  const Link result{mode, generation, peer};
  portEXIT_CRITICAL(&lock);
  return result;
}

bool AppRadio::parseCode(const char *text, size_t length, uint32_t &code) {
  if (length != codeLength) return false;
  code = 0;
  for (size_t i = 0; i < length; ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    code = code * 10 + uint32_t(text[i] - '0');
  }
  return true;
}

bool AppRadio::authorize(Mode requested, uint32_t code, uint32_t &stamp) {
  portENTER_CRITICAL(&lock);
  const bool authorized = mode == requested && passcode == code;
  stamp = generation;
  portEXIT_CRITICAL(&lock);
  return authorized;
}

void AppRadio::setPeer(uint32_t stamp, bool connected) {
  portENTER_CRITICAL(&lock);
  if (mode != Mode::Closed && stamp == generation) peer = connected;
  portEXIT_CRITICAL(&lock);
}

AppRadio::Delivery AppRadio::inbound(uint32_t stamp, const char *data, size_t length) {
  if (!length || length > maxMessage) return Delivery::Unauthorized;
  portENTER_CRITICAL(&lock);
  auto result = Delivery::Unauthorized;
  if (mode != Mode::Closed && stamp == generation) {
    if (!incoming.length) {
      memcpy(incoming.bytes, data, length);
      incoming.length = length;
      result = Delivery::Accepted;
    } else result = Delivery::Busy;
  }
  portEXIT_CRITICAL(&lock);
  return result;
}

size_t AppRadio::outbound(uint32_t stamp, char (&data)[maxMessage]) {
  portENTER_CRITICAL(&lock);
  const size_t length = mode != Mode::Closed && stamp == generation ? outgoing.length : 0;
  if (length) memcpy(data, outgoing.bytes, length);
  portEXIT_CRITICAL(&lock);
  return length;
}

bool AppRadio::publish(const char *data, size_t length) {
  if (!length || length > maxMessage) return false;
  portENTER_CRITICAL(&lock);
  const bool open = mode != Mode::Closed;
  if (open) {
    memcpy(outgoing.bytes, data, length);
    outgoing.length = length;
  }
  portEXIT_CRITICAL(&lock);
  return open;
}

size_t AppRadio::take(char (&data)[maxMessage]) {
  portENTER_CRITICAL(&lock);
  const size_t length = incoming.length;
  if (length) memcpy(data, incoming.bytes, length);
  incoming.length = 0;
  portEXIT_CRITICAL(&lock);
  return length;
}
