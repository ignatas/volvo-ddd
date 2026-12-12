#pragma once
#include <Arduino.h>

/*
  XC70 MY2005 · D5244T (EDC15C) · AW55-51SN · Haldex DEM

  Guaranteed-ish (same P2 modules as petrol DDD / P2-informer):
    TCM 0x6E, DEM 0x1A, REM 0x46

  Diesel ECM:
    Address is typically 0x11 (EDC15C), NOT petrol ME7 0x7A.
    Firmware auto-probes 0x11 then 0x7A.
    Exact diesel DIDs vary — ECM entries try several candidates; UI shows raw log.
*/

enum SensorId : uint8_t {
  S_ECM_COOLANT = 0,
  S_ECM_BOOST,
  S_ECM_RPM,
  S_ECM_IAT,
  S_TCM_ATF,
  S_TCM_GEAR_POS,
  S_TCM_GEAR_RATIO,
  S_TCM_TORQUE,
  S_DEM_OIL_TEMP,
  S_DEM_OIL_PRES,
  S_DEM_PUMP_CUR,
  S_DEM_SOL_CUR,
  S_DEM_REAR_PCT,
  S_REM_BATT,
  S_COUNT
};

enum BusKind : uint8_t { BUS_HS = 0, BUS_LS = 1 };

struct SensorDef {
  SensorId id;
  const char *key;
  const char *label;
  const char *unit;
  BusKind bus;
  uint8_t ecu_addr;      // 0xFF = use detected ECM address
  const uint8_t *req;
  uint8_t req_len;
  bool ecm_family;       // only poll after ECM address detected (or always try)
  bool provisional;
};

static const uint8_t REQ_ECM_COOLANT_A[] = {0xa6, 0x10, 0xd8, 0x01};
static const uint8_t REQ_ECM_COOLANT_B[] = {0xa6, 0x10, 0xb8, 0x01};
static const uint8_t REQ_ECM_BOOST_A[]   = {0xa6, 0x12, 0x9d, 0x01};
static const uint8_t REQ_ECM_BOOST_B[]   = {0xa6, 0x10, 0xef, 0x01};
static const uint8_t REQ_ECM_RPM_A[]     = {0xa6, 0x10, 0x1d, 0x01};
static const uint8_t REQ_ECM_RPM_B[]     = {0xa6, 0x10, 0x93, 0x01};
static const uint8_t REQ_ECM_IAT_A[]     = {0xa6, 0x10, 0xce, 0x01};
static const uint8_t REQ_ECM_IAT_B[]     = {0xa6, 0x10, 0xaf, 0x01};

static const uint8_t REQ_TCM_ATF[]     = {0xa5, 0x0c, 0x01};
static const uint8_t REQ_TCM_GEAR[]    = {0xa5, 0x01, 0x01};
static const uint8_t REQ_TCM_RATIO[]   = {0xa5, 0x93, 0x01};
static const uint8_t REQ_TCM_TORQUE[]  = {0xa5, 0x15, 0x01};

static const uint8_t REQ_DEM_PUMP[]    = {0xa6, 0x00, 0x05, 0x01};
static const uint8_t REQ_DEM_PRES[]    = {0xa6, 0x00, 0x03, 0x01};
static const uint8_t REQ_DEM_TEMP[]    = {0xa6, 0x00, 0x02, 0x01};

static const uint8_t REQ_REM_BATT[]    = {0xa6, 0xd0, 0xd4, 0x01};

// Primary poll set. ECM uses address 0xFF (= runtime detected).
static const SensorDef kSensors[] = {
  {S_ECM_COOLANT, "coolant",    "Coolant",         "C",   BUS_HS, 0xFF, REQ_ECM_COOLANT_A, 4, true,  true},
  {S_ECM_BOOST,   "boost",      "Boost",           "bar", BUS_HS, 0xFF, REQ_ECM_BOOST_A,   4, true,  true},
  {S_ECM_RPM,     "rpm",        "Engine RPM",      "rpm", BUS_HS, 0xFF, REQ_ECM_RPM_A,     4, true,  true},
  {S_ECM_IAT,     "iat",        "Intake air temp", "C",   BUS_HS, 0xFF, REQ_ECM_IAT_A,     4, true,  true},
  {S_TCM_ATF,     "atf",        "ATF temperature", "C",   BUS_HS, 0x6e, REQ_TCM_ATF,       3, false, false},
  {S_TCM_GEAR_POS,"gear",       "Selector",        "",    BUS_HS, 0x6e, REQ_TCM_GEAR,      3, false, false},
  {S_TCM_GEAR_RATIO,"ratio",    "Gear ratio",      "",    BUS_HS, 0x6e, REQ_TCM_RATIO,     3, false, false},
  {S_TCM_TORQUE,  "torque",     "Engine torque",   "Nm",  BUS_HS, 0x6e, REQ_TCM_TORQUE,    3, false, false},
  {S_DEM_OIL_TEMP,"haldex_t",   "Haldex oil temp", "C",   BUS_HS, 0x1a, REQ_DEM_TEMP,      4, false, false},
  {S_DEM_OIL_PRES,"haldex_p",   "Haldex pressure", "bar", BUS_HS, 0x1a, REQ_DEM_PRES,      4, false, false},
  {S_DEM_PUMP_CUR,"haldex_pump","Haldex pump",     "mA",  BUS_HS, 0x1a, REQ_DEM_PUMP,      4, false, false},
  {S_DEM_SOL_CUR, "haldex_sol", "Haldex solenoid", "mA",  BUS_HS, 0x00, nullptr,           0, false, false},
  {S_DEM_REAR_PCT,"rear_pct",   "Rear engagement", "%",   BUS_HS, 0x00, nullptr,           0, false, false},
  {S_REM_BATT,    "battery",    "Battery",         "V",   BUS_LS, 0x46, REQ_REM_BATT,      4, false, false},
};

static constexpr size_t kSensorCount = sizeof(kSensors) / sizeof(kSensors[0]);

// Alternate ECM DIDs tried automatically if primary stays invalid
struct EcmAlt {
  SensorId id;
  const uint8_t *req;
  uint8_t req_len;
};
static const EcmAlt kEcmAlts[] = {
  {S_ECM_COOLANT, REQ_ECM_COOLANT_B, 4},
  {S_ECM_BOOST,   REQ_ECM_BOOST_B,   4},
  {S_ECM_RPM,     REQ_ECM_RPM_B,     4},
  {S_ECM_IAT,     REQ_ECM_IAT_B,     4},
};
static constexpr size_t kEcmAltCount = sizeof(kEcmAlts) / sizeof(kEcmAlts[0]);
