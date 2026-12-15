#pragma once

#include <stddef.h>
#include <stdint.h>

// One foreground app owns an ephemeral link. The radio tasks never enter Lua.
namespace AppRadio {
constexpr size_t maxMessage = 20;
constexpr size_t codeLength = 6;
enum class Mode : uint8_t { Closed, Wifi, Ble };
enum class Delivery : uint8_t { Accepted, Unauthorized, Busy };
struct Link {
  Mode mode;
  uint32_t generation;
  bool peer;
};

uint32_t open(Mode mode);
void close();
Link status();
bool authorize(Mode mode, uint32_t code, uint32_t &generation);
bool parseCode(const char *text, size_t length, uint32_t &code);
void setPeer(uint32_t generation, bool connected);
Delivery inbound(uint32_t generation, const char *data, size_t length);
size_t outbound(uint32_t generation, char (&data)[maxMessage]);
bool publish(const char *data, size_t length);
size_t take(char (&data)[maxMessage]);
}
