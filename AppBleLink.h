#pragma once

#include <stdint.h>

namespace AppBleLink {
bool registerService();              // After nimble_port_init, before host sync.
void initEvent();
void deinitEvent();
void reset();                        // NimBLE host task.
void sync(uint8_t addressType);      // NimBLE host task.
void service();                      // Launcher task, while NimBLE is running.
}
