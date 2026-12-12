#pragma once

/*
  LILYGO T-2CAN (classic CAN / MCP2515), verified against:
  https://github.com/Xinyuan-LilyGO/T-2Can/blob/main/libraries/private_library/pin_config.h
  https://github.com/ramdoor/JK_BMS_T2CAN (crystal = 16 MHz)

  CAN A = MCP2515 (SPI)
  CAN B = TWAI (GPIO 6/7)

  In this project:
    TWAI  -> HS CAN 500 kbit/s  (ECM / TCM / DEM)
    MCP   -> LS CAN 125 kbit/s  (REM / body)

  DISABLE onboard 120Ω termination jumpers — car already has terminators.
*/

#if defined(BOARD_LILYGO_T2CAN)
  #define PIN_TWAI_TX           7
  #define PIN_TWAI_RX           6
  #define PIN_MCP_CS            10
  #define PIN_MCP_INT           8
  #define PIN_MCP_RST           9
  #define PIN_MCP_SCK           12
  #define PIN_MCP_MOSI          11
  #define PIN_MCP_MISO          13
  #define MCP_USE_16MHZ         1
  #define HS_USE_TWAI           1
#elif defined(BOARD_ESP32_CAN_X2)
  #define PIN_TWAI_TX           1
  #define PIN_TWAI_RX           2
  #define PIN_MCP_CS            10
  #define PIN_MCP_INT           46
  #define PIN_MCP_RST           (-1)
  #define PIN_MCP_SCK           12
  #define PIN_MCP_MOSI          11
  #define PIN_MCP_MISO          13
  #define MCP_USE_16MHZ         1
  #define HS_USE_TWAI           1
#else
  #error "Select env: lilygo_t2can or esp32_can_x2"
#endif

#define CAN_HS_BITRATE          500000
#define CAN_LS_BITRATE          125000

#define WIFI_AP_SSID            "Volvo-DDD"
#define WIFI_AP_PASS            "volvo2005"
#define WIFI_AP_CHANNEL         1

#define POLL_INTERVAL_MS        1000
