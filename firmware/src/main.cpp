#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

#include "board_pins.h"
#include "can_volvo.h"
#include "web_ui.h"

static WebServer server(80);
static volatile bool g_polling = false;
static uint32_t g_last_poll_ms = 0;
static char g_json[3072];

static void handle_root() { server.send_P(200, "text/html", INDEX_HTML); }

static void handle_status() {
  char buf[160];
  snprintf(buf, sizeof(buf),
           "{\"polling\":%s,\"uptime_ms\":%lu,\"ecm_addr\":\"0x%02X\",\"ecm_detected\":%s}",
           g_polling ? "true" : "false",
           (unsigned long)millis(),
           can_volvo_ecm_addr(),
           can_volvo_ecm_detected() ? "true" : "false");
  server.send(200, "application/json", buf);
}

static void handle_start() {
  g_polling = true;
  server.send(200, "application/json", "{\"ok\":true,\"polling\":true}");
}

static void handle_stop() {
  g_polling = false;
  server.send(200, "application/json", "{\"ok\":true,\"polling\":false}");
}

static void handle_data() {
  can_volvo_fill_json(g_json, sizeof(g_json));
  server.send(200, "application/json", g_json);
}

static void handle_log() {
  can_volvo_fill_log_json(g_json, sizeof(g_json));
  server.send(200, "application/json", g_json);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("=== Volvo DDD ESP32 gateway ===");
  Serial.println("Target: XC70 MY2005 D5244T AW55 AWD");

  bool ok = can_volvo_begin();
  Serial.println(ok ? "CAN init OK" : "CAN init FAILED — check wiring/termination/crystal");

  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS, WIFI_AP_CHANNEL);
  IPAddress ip = WiFi.softAPIP();
  Serial.printf("WiFi AP SSID=%s PASS=%s\n", WIFI_AP_SSID, WIFI_AP_PASS);
  Serial.printf("Open http://%s/\n", ip.toString().c_str());

  server.on("/", HTTP_GET, handle_root);
  server.on("/api/status", HTTP_GET, handle_status);
  server.on("/api/data", HTTP_GET, handle_data);
  server.on("/api/log", HTTP_GET, handle_log);
  server.on("/api/start", HTTP_POST, handle_start);
  server.on("/api/stop", HTTP_POST, handle_stop);
  server.on("/api/start", HTTP_OPTIONS, []() { server.send(204); });
  server.on("/api/stop", HTTP_OPTIONS, []() { server.send(204); });
  server.begin();
}

void loop() {
  server.handleClient();
  can_volvo_process();

  if (g_polling && (millis() - g_last_poll_ms >= POLL_INTERVAL_MS)) {
    g_last_poll_ms = millis();
    can_volvo_poll_once();
  }
}
