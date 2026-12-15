#include "AppBleLink.h"
#include "AppRadio.h"

#include <Arduino.h>
#include <sdkconfig.h>

#if CONFIG_BT_NIMBLE_ENABLED && CONFIG_BT_NIMBLE_ROLE_PERIPHERAL && CONFIG_BT_NIMBLE_GATT_SERVER
extern "C" {
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
}

namespace {
// 967c2010 / 2011 / 2012-3771-4cd5-8aad-525799ae465b
const ble_uuid128_t serviceUuid = BLE_UUID128_INIT(0x5b,0x46,0xae,0x99,0x57,0x52,0xad,0x8a,0xd5,0x4c,0x71,0x37,0x10,0x20,0x7c,0x96);
const ble_uuid128_t inputUuid = BLE_UUID128_INIT(0x5b,0x46,0xae,0x99,0x57,0x52,0xad,0x8a,0xd5,0x4c,0x71,0x37,0x11,0x20,0x7c,0x96);
const ble_uuid128_t outputUuid = BLE_UUID128_INIT(0x5b,0x46,0xae,0x99,0x57,0x52,0xad,0x8a,0xd5,0x4c,0x71,0x37,0x12,0x20,0x7c,0x96);
constexpr auto noHandle = BLE_HS_CONN_HANDLE_NONE;
constexpr char advertisingName[] = "PP Link";
ble_npl_event event;
uint16_t appConnection = noHandle;
uint32_t generation = 0;
uint32_t lastService = 0;
uint32_t connectedAt = 0;
uint32_t lastRequest = 0;
bool enabled = false;
bool synced = false;
bool authenticated = false;
uint8_t addressType;
int onGap(ble_gap_event *change, void *);

int access(uint16_t connection, uint16_t, ble_gatt_access_ctxt *context, void *) {
  const auto state = AppRadio::status();
  if (connection != appConnection || state.mode != AppRadio::Mode::Ble || state.generation != generation) {
    return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
  }
  char bytes[AppRadio::maxMessage];
  if (context->op == BLE_GATT_ACCESS_OP_READ_CHR) {
    if (!authenticated) return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
    const size_t length = AppRadio::outbound(generation, bytes);
    return length && os_mbuf_append(context->om, bytes, length) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
  }
  const uint16_t length = OS_MBUF_PKTLEN(context->om);
  if (!length || length > sizeof(bytes) || ble_hs_mbuf_to_flat(context->om, bytes, sizeof(bytes), nullptr)) {
    return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  }
  if (!authenticated) {
    uint32_t code, stamp;
    if (!AppRadio::parseCode(bytes, length, code) ||
        !AppRadio::authorize(AppRadio::Mode::Ble, code, stamp) || stamp != generation) {
      // Leave the service available for a new connection after a bad code.
      ble_gap_terminate(connection, BLE_ERR_REM_USER_CONN_TERM);
      return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
    }
    authenticated = true;
    AppRadio::setPeer(generation, true);
    return 0;
  }
  switch (AppRadio::inbound(generation, bytes, length)) {
    case AppRadio::Delivery::Accepted: return 0;
    case AppRadio::Delivery::Busy: return BLE_ATT_ERR_INSUFFICIENT_RES;
    default: return BLE_ATT_ERR_INSUFFICIENT_AUTHOR;
  }
}

const ble_gatt_chr_def characteristics[] = {
  {.uuid = &inputUuid.u, .access_cb = access, .flags = BLE_GATT_CHR_F_WRITE},
  {.uuid = &outputUuid.u, .access_cb = access, .flags = BLE_GATT_CHR_F_READ},
  {},
};
const ble_gatt_svc_def services[] = {
  {.type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = &serviceUuid.u, .characteristics = characteristics},
  {},
};

void refresh(ble_npl_event *) {
  if (!synced) return;
  const auto state = AppRadio::status();
  if (state.mode != AppRadio::Mode::Ble || state.generation != generation) {
    if (ble_gap_adv_active()) {
      // NimBLE needs a separate event before starting advertising again.
      ble_gap_adv_stop();
      return;
    }
    authenticated = false;
    if (appConnection != noHandle) {
      ble_gap_terminate(appConnection, BLE_ERR_REM_USER_CONN_TERM);
      return;
    }
    generation = state.generation;
  }
  if (appConnection != noHandle) {
    if (!authenticated && millis() - connectedAt >= 15000) {
      ble_gap_terminate(appConnection, BLE_ERR_REM_USER_CONN_TERM);
    }
    return;
  }
  if (state.mode != AppRadio::Mode::Ble || ble_gap_adv_active()) return;
  ble_hs_adv_fields fields{};
  fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  fields.name = reinterpret_cast<const uint8_t *>(advertisingName);
  fields.name_len = sizeof(advertisingName) - 1;
  fields.name_is_complete = 1;
  fields.uuids128 = const_cast<ble_uuid128_t *>(&serviceUuid);
  fields.num_uuids128 = 1;
  fields.uuids128_is_complete = 1;
  if (ble_gap_adv_set_fields(&fields) != 0) return;
  ble_gap_adv_params parameters{};
  parameters.conn_mode = BLE_GAP_CONN_MODE_UND;
  parameters.disc_mode = BLE_GAP_DISC_MODE_GEN;
  ble_gap_adv_start(addressType, nullptr, BLE_HS_FOREVER, &parameters, onGap, nullptr);
}

int onGap(ble_gap_event *change, void *) {
  if (change->type == BLE_GAP_EVENT_CONNECT && !change->connect.status) {
    appConnection = change->connect.conn_handle;
    connectedAt = millis();
    authenticated = false;
    const auto state = AppRadio::status();
    if (state.mode != AppRadio::Mode::Ble || state.generation != generation) {
      ble_gap_terminate(appConnection, BLE_ERR_REM_USER_CONN_TERM);
    }
  } else if (change->type == BLE_GAP_EVENT_DISCONNECT && change->disconnect.conn.conn_handle == appConnection) {
    AppRadio::setPeer(generation, false);
    appConnection = noHandle;
    authenticated = false;
    refresh(nullptr);
  }
  return 0;
}
}

bool AppBleLink::registerService() {
  ble_svc_gap_init();
  ble_svc_gatt_init();
  ble_svc_gap_device_name_set(advertisingName);
  enabled = ble_gatts_count_cfg(services) == 0 && ble_gatts_add_svcs(services) == 0;
  return enabled;
}
void AppBleLink::initEvent() {
  if (enabled) ble_npl_event_init(&event, refresh, nullptr);
}
void AppBleLink::deinitEvent() {
  if (enabled) ble_npl_event_deinit(&event);
  enabled = false;
  reset();
}
void AppBleLink::reset() {
  synced = authenticated = false;
  AppRadio::setPeer(generation, false);
  appConnection = noHandle;
}
void AppBleLink::sync(uint8_t type) {
  addressType = type;
  synced = enabled;
}
void AppBleLink::service() {
  if (!enabled) return;
  const auto state = AppRadio::status();
  const uint32_t now = millis();
  if (state.generation == lastRequest && (state.mode != AppRadio::Mode::Ble || now - lastService < 400)) return;
  lastRequest = state.generation;
  lastService = now;
  ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &event);
}
#else
bool AppBleLink::registerService() { return false; }
void AppBleLink::initEvent() {}
void AppBleLink::deinitEvent() {}
void AppBleLink::reset() {}
void AppBleLink::sync(uint8_t) {}
void AppBleLink::service() {}
#endif
