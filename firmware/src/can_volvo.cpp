#include "can_volvo.h"
#include "board_pins.h"

#include <SPI.h>
#include <driver/twai.h>
#include <mcp2515.h>

static SensorValue g_values[S_COUNT];
static MCP2515 *g_mcp = nullptr;
static size_t g_poll_idx = 0;
static size_t g_alt_idx = 0;

// Diesel EDC15C is usually 0x11; petrol ME7 is 0x7A. Probe both.
static uint8_t g_ecm_addr = 0x11;
static bool g_ecm_detected = false;
static uint8_t g_probe_phase = 0; // 0=try 0x11, 1=try 0x7A, 2=done
static uint32_t g_probe_sent_ms = 0;

struct RawFrame {
  uint32_t id;
  uint8_t len;
  uint8_t data[8];
  uint32_t ms;
  char bus; // 'H' or 'L'
};
static constexpr size_t kLogSize = 24;
static RawFrame g_log[kLogSize];
static size_t g_log_w = 0;
static size_t g_log_n = 0;

static void log_frame(char bus, uint32_t id, const uint8_t *d, uint8_t len) {
  RawFrame &f = g_log[g_log_w];
  f.bus = bus;
  f.id = id;
  f.len = len > 8 ? 8 : len;
  memcpy(f.data, d, f.len);
  f.ms = millis();
  g_log_w = (g_log_w + 1) % kLogSize;
  if (g_log_n < kLogSize) g_log_n++;
}

static float clamp01(float v) {
  if (v < 0) return 0;
  if (v > 1) return 1;
  return v;
}

static void set_value(SensorId id, float v) {
  g_values[id].valid = true;
  g_values[id].value = v;
  g_values[id].updated_ms = millis();
}

static void update_rear_pct() {
  if (!g_values[S_DEM_OIL_PRES].valid) return;
  float pct = clamp01(g_values[S_DEM_OIL_PRES].value / 12.0f) * 100.0f;
  set_value(S_DEM_REAR_PCT, pct);
}

static bool twai_send(uint32_t id, const uint8_t data[8]) {
  twai_message_t msg = {};
  msg.identifier = id;
  msg.extd = 1;
  msg.data_length_code = 8;
  memcpy(msg.data, data, 8);
  return twai_transmit(&msg, pdMS_TO_TICKS(20)) == ESP_OK;
}

static bool mcp_send(uint32_t id, const uint8_t data[8]) {
  if (!g_mcp) return false;
  struct can_frame frame = {};
  frame.can_id = id | CAN_EFF_FLAG;
  frame.can_dlc = 8;
  memcpy(frame.data, data, 8);
  return g_mcp->sendMessage(&frame) == MCP2515::ERROR_OK;
}

static bool bus_send(BusKind bus, uint32_t id, const uint8_t data[8]) {
#if HS_USE_TWAI
  if (bus == BUS_HS) return twai_send(id, data);
  return mcp_send(id, data);
#else
  if (bus == BUS_HS) return mcp_send(id, data);
  return twai_send(id, data);
#endif
}

static void send_vida(BusKind bus, uint8_t ecu, const uint8_t *req, uint8_t req_len) {
  if (!req || req_len == 0 || req_len > 6) return;
  uint8_t data[8] = {0};
  data[0] = (uint8_t)(0xc8 + req_len + 1);
  data[1] = ecu;
  for (uint8_t i = 0; i < req_len; i++) data[2 + i] = req[i];
  bus_send(bus, 0x0ffffe, data);
}

static void send_sensor(const SensorDef &s) {
  if (!s.req || !s.req_len) return;
  uint8_t ecu = s.ecu_addr;
  if (ecu == 0xFF) {
    if (!g_ecm_detected && g_probe_phase < 2) return;
    ecu = g_ecm_addr;
  }
  if (ecu == 0x00) return;
  send_vida(s.bus, ecu, s.req, s.req_len);
}

static void decode_payload(uint8_t ecu, const uint8_t *b, uint8_t len) {
  if (len < 5) return;
  // b[0]=len/flags, b[1]=ecu, b[2]=service|0x40, then DID/data
  const uint8_t svc = b[2];

  if (ecu == g_ecm_addr || ecu == 0x11 || ecu == 0x7a) {
    if (!g_ecm_detected && (ecu == 0x11 || ecu == 0x7a) && (svc == 0xe6 || svc == 0xe5)) {
      g_ecm_addr = ecu;
      g_ecm_detected = true;
      g_probe_phase = 2;
      Serial.printf("ECM address detected: 0x%02X\n", g_ecm_addr);
    }
  }

  if (svc == 0xe6 && len >= 6) {
    uint8_t d0 = b[3], d1 = (len > 4) ? b[4] : 0;
    uint8_t v0 = (len > 5) ? b[5] : 0;
    uint8_t v1 = (len > 6) ? b[6] : 0;

    // Coolant candidates
    if (d0 == 0x10 && (d1 == 0xd8 || d1 == 0xb8 || d1 == 0xdd)) {
      set_value(S_ECM_COOLANT, v0 * 0.75f - 48.0f);
    }
    // Boost A6 12 9D (*10 hPa absolute) → relative bar approx
    if (d0 == 0x12 && d1 == 0x9d) {
      set_value(S_ECM_BOOST, (v0 * 10.0f / 1000.0f) - 1.0f);
    }
    // Boost petrol-style A6 10 EF
    if (d0 == 0x10 && d1 == 0xef && len > 6) {
      set_value(S_ECM_BOOST, ((256.0f * v0 + v1) / 25.6f / 1000.0f) - 1.0f);
    }
    // RPM A6 10 1D (*40)
    if (d0 == 0x10 && d1 == 0x1d) {
      set_value(S_ECM_RPM, v0 * 40.0f);
    }
    // RPM petrol A6 10 93
    if (d0 == 0x10 && d1 == 0x93 && len > 6) {
      set_value(S_ECM_RPM, (256.0f * v0 + v1) / 4.0f);
    }
    // IAT
    if (d0 == 0x10 && (d1 == 0xce || d1 == 0xaf || d1 == 0x09)) {
      set_value(S_ECM_IAT, v0 * 0.75f - 48.0f);
    }
  }

  if (ecu == 0x6e && svc == 0xe5) {
    uint8_t did = b[3];
    if (did == 0x0c && len > 7) {
      int16_t t = (int16_t)((b[6] << 8) | b[7]);
      set_value(S_TCM_ATF, (float)t);
    }
    if (did == 0x01 && len > 5) {
      set_value(S_TCM_GEAR_POS, (float)(b[5] & 0x03));
    }
    if (did == 0x93 && len > 5) {
      uint16_t raw = (uint16_t)((b[4] << 8) | b[5]);
      set_value(S_TCM_GEAR_RATIO, raw == 0xffff ? 0.0f : raw * 0.001f);
    }
    if (did == 0x15 && len > 7) {
      int16_t tq = (int16_t)((b[6] << 8) | b[7]);
      set_value(S_TCM_TORQUE, (float)tq);
    }
  }

  if (ecu == 0x1a && svc == 0xe6) {
    if (b[3] == 0x00 && b[4] == 0x05 && len >= 7) {
      set_value(S_DEM_PUMP_CUR, (float)(int16_t)((b[5] << 8) | b[6]));
      if (len >= 8) set_value(S_DEM_SOL_CUR, (float)(int16_t)(b[7] << 8));
    }
    if (b[3] == 0x00 && b[4] == 0x03 && len > 5) {
      set_value(S_DEM_OIL_PRES, b[5] * 0.0164f);
      update_rear_pct();
    }
    if (b[3] == 0x00 && b[4] == 0x02 && len > 5) {
      set_value(S_DEM_OIL_TEMP, (float)(int8_t)b[5]);
    }
  }

  if (ecu == 0x46 && svc == 0xe6) {
    if (b[3] == 0xd0 && b[4] == 0xd4 && len > 5) {
      set_value(S_REM_BATT, b[5] / 8.0f);
    }
  }
}

static void decode_frame(char bus, uint32_t id, const uint8_t *b, uint8_t len) {
  log_frame(bus, id, b, len);
  if (len < 2) return;
  decode_payload(b[1], b, len);
}

static void process_twai_rx() {
  twai_message_t msg;
  while (twai_receive(&msg, 0) == ESP_OK) {
    if (!msg.extd) continue;
    decode_frame('H', msg.identifier, msg.data, msg.data_length_code);
  }
}

static void process_mcp_rx() {
  if (!g_mcp) return;
  struct can_frame frame;
  while (g_mcp->readMessage(&frame) == MCP2515::ERROR_OK) {
    uint32_t id = frame.can_id & CAN_EFF_MASK;
    decode_frame('L', id, frame.data, frame.can_dlc);
  }
}

static void mcp_reset_pin() {
#if PIN_MCP_RST >= 0
  pinMode(PIN_MCP_RST, OUTPUT);
  digitalWrite(PIN_MCP_RST, HIGH);
  delay(50);
  digitalWrite(PIN_MCP_RST, LOW);
  delay(50);
  digitalWrite(PIN_MCP_RST, HIGH);
  delay(50);
#endif
}

bool can_volvo_begin() {
  twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(
      (gpio_num_t)PIN_TWAI_TX, (gpio_num_t)PIN_TWAI_RX, TWAI_MODE_NORMAL);
#if HS_USE_TWAI
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
#else
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_125KBITS();
#endif
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  if (twai_driver_install(&g_config, &t_config, &f_config) != ESP_OK) {
    Serial.println("TWAI install failed");
    return false;
  }
  if (twai_start() != ESP_OK) {
    Serial.println("TWAI start failed");
    return false;
  }

  mcp_reset_pin();
  SPI.begin(PIN_MCP_SCK, PIN_MCP_MISO, PIN_MCP_MOSI, PIN_MCP_CS);
  g_mcp = new MCP2515(PIN_MCP_CS);
  if (g_mcp->reset() != MCP2515::ERROR_OK) {
    Serial.println("MCP2515 reset failed");
    return false;
  }

#if MCP_USE_16MHZ
  const CAN_CLOCK clk = MCP_16MHZ;
#else
  const CAN_CLOCK clk = MCP_8MHZ;
#endif

#if HS_USE_TWAI
  if (g_mcp->setBitrate(CAN_125KBPS, clk) != MCP2515::ERROR_OK) {
    Serial.println("MCP bitrate failed");
    return false;
  }
#else
  if (g_mcp->setBitrate(CAN_500KBPS, clk) != MCP2515::ERROR_OK) {
    Serial.println("MCP bitrate failed");
    return false;
  }
#endif
  g_mcp->setNormalMode();

  for (size_t i = 0; i < S_COUNT; i++) g_values[i] = {};
  g_ecm_addr = 0x11;
  g_ecm_detected = false;
  g_probe_phase = 0;
  Serial.println("CAN ready: TWAI=HS500k MCP=LS125k crystal=16MHz");
  return true;
}

static void probe_ecm_tick() {
  if (g_ecm_detected || g_probe_phase >= 2) return;
  uint32_t now = millis();
  if (g_probe_sent_ms && (now - g_probe_sent_ms) < 400) return;

  uint8_t addr = (g_probe_phase == 0) ? 0x11 : 0x7a;
  // Generic coolant-style probe
  static const uint8_t probe[] = {0xa6, 0x10, 0xd8, 0x01};
  send_vida(BUS_HS, addr, probe, 4);
  // Also try RPM-style
  static const uint8_t probe2[] = {0xa6, 0x10, 0x1d, 0x01};
  delay(20);
  send_vida(BUS_HS, addr, probe2, 4);

  g_probe_sent_ms = now;
  if (g_probe_phase == 0) {
    g_probe_phase = 1;
  } else {
    // Keep last guess 0x11 even if silent; user can still see TCM/DEM
    g_probe_phase = 2;
    g_ecm_addr = 0x11;
    Serial.println("ECM probe done (no reply yet) — keeping 0x11, TCM/DEM still polled");
  }
}

void can_volvo_poll_once() {
  probe_ecm_tick();

  const size_t max_per_tick = 8;
  size_t sent = 0;
  while (sent < max_per_tick) {
    const SensorDef &s = kSensors[g_poll_idx % kSensorCount];
    g_poll_idx++;
    if (s.req && s.req_len && s.ecu_addr != 0x00) {
      if (s.ecu_addr == 0xFF && !g_ecm_detected && g_probe_phase < 2) {
        // wait for probe
      } else {
        send_sensor(s);
        sent++;
        delay(12);
      }
    }
  }

  // Periodically try alternate ECM DIDs if primary still empty
  if (g_ecm_detected || g_probe_phase >= 2) {
    const EcmAlt &alt = kEcmAlts[g_alt_idx % kEcmAltCount];
    g_alt_idx++;
    if (!g_values[alt.id].valid) {
      send_vida(BUS_HS, g_ecm_addr, alt.req, alt.req_len);
    }
  }
}

void can_volvo_process() {
  process_twai_rx();
  process_mcp_rx();
}

SensorValue can_volvo_get(SensorId id) {
  if (id >= S_COUNT) return {};
  return g_values[id];
}

uint8_t can_volvo_ecm_addr() { return g_ecm_addr; }
bool can_volvo_ecm_detected() { return g_ecm_detected; }

static const char *gear_name(float v) {
  switch ((int)v & 3) {
    case 0: return "P";
    case 1: return "R";
    case 2: return "N";
    case 3: return "D";
    default: return "?";
  }
}

void can_volvo_fill_json(char *buf, size_t buflen) {
  size_t n = 0;
  auto append = [&](const char *s) {
    while (*s && n + 1 < buflen) buf[n++] = *s++;
  };
  auto append_num = [&](float v, int digits) {
    char tmp[24];
    dtostrf(v, 0, digits, tmp);
    append(tmp);
  };

  append("{\"ok\":true,\"ecm_addr\":\"0x");
  char hx[8];
  snprintf(hx, sizeof(hx), "%02X", g_ecm_addr);
  append(hx);
  append("\",\"ecm_detected\":");
  append(g_ecm_detected ? "true" : "false");
  append(",\"sensors\":{");

  bool first = true;
  for (size_t i = 0; i < kSensorCount; i++) {
    const SensorDef &d = kSensors[i];
    SensorValue sv = g_values[d.id];
    if (!first) append(",");
    first = false;
    append("\"");
    append(d.key);
    append("\":{\"label\":\"");
    append(d.label);
    append("\",\"unit\":\"");
    append(d.unit);
    append("\",\"provisional\":");
    append(d.provisional ? "true" : "false");
    append(",\"valid\":");
    append(sv.valid ? "true" : "false");
    append(",\"value\":");
    if (!sv.valid) {
      append("null");
    } else if (d.id == S_TCM_GEAR_POS) {
      append("\"");
      append(gear_name(sv.value));
      append("\"");
    } else {
      append_num(sv.value, d.id == S_ECM_RPM || d.id == S_DEM_REAR_PCT ? 0 : 2);
    }
    append("}");
  }
  append("}}");
  buf[n] = 0;
}

void can_volvo_fill_log_json(char *buf, size_t buflen) {
  size_t n = 0;
  auto append = [&](const char *s) {
    while (*s && n + 1 < buflen) buf[n++] = *s++;
  };
  append("{\"frames\":[");
  size_t start = (g_log_n < kLogSize) ? 0 : g_log_w;
  bool first = true;
  for (size_t i = 0; i < g_log_n; i++) {
    const RawFrame &f = g_log[(start + i) % kLogSize];
    if (!first) append(",");
    first = false;
    char line[96];
    snprintf(line, sizeof(line),
             "{\"bus\":\"%c\",\"id\":\"%08lX\",\"t\":%lu,\"data\":\"",
             f.bus, (unsigned long)f.id, (unsigned long)f.ms);
    append(line);
    for (uint8_t b = 0; b < f.len; b++) {
      char hx[4];
      snprintf(hx, sizeof(hx), "%02X", f.data[b]);
      append(hx);
      if (b + 1 < f.len) append(" ");
    }
    append("\"}");
  }
  append("]}");
  buf[n] = 0;
}
