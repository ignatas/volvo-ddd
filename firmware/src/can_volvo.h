#pragma once
#include <Arduino.h>
#include "profile_d5244t.h"

struct SensorValue {
  bool valid = false;
  float value = 0;
  uint32_t updated_ms = 0;
};

bool can_volvo_begin();
void can_volvo_poll_once();
void can_volvo_process();
SensorValue can_volvo_get(SensorId id);
void can_volvo_fill_json(char *buf, size_t buflen);
void can_volvo_fill_log_json(char *buf, size_t buflen);
uint8_t can_volvo_ecm_addr();
bool can_volvo_ecm_detected();
