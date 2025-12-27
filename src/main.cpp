#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "DHTesp.h"
#include <LiquidCrystal_I2C.h>

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";

const char* TEMP_POST_URL = "https://medfront-backend.onrender.com/api/SensorReadings";
const char* TEMP_SENSOR_ID = "09aeb458-63b0-4c5b-ac55-c363d9527061";

const int DHT_PIN = 15;
DHTesp dht;

#define I2C_ADDR     0x27
#define LCD_COLUMNS  16
#define LCD_LINES    2
LiquidCrystal_I2C lcd(I2C_ADDR, LCD_COLUMNS, LCD_LINES);

unsigned long lastTempSend = 0;
const unsigned long TEMP_SEND_INTERVAL_MS = 5000;

void lcdShow(const String& l1, const String& l2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(l2.substring(0, 16));
}

bool ensureWifiConnected(unsigned long timeoutMs = 8000) {
  if (WiFi.status() == WL_CONNECTED) return true;

  Serial.println("[WiFi] Reconnecting...");
  WiFi.disconnect(true);
  delay(200);

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[WiFi] Connected");
    Serial.print("[WiFi] IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }

  Serial.println("[WiFi] Connect timeout");
  return false;
}

bool postJson(const String& url, const String& json, int& httpCodeOut, String& respOut) {
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;

  if (!http.begin(client, url)) {
    Serial.println("[HTTP] begin failed");
    httpCodeOut = -1;
    return false;
  }

  http.setTimeout(6000);
  http.addHeader("Content-Type", "application/json");

  Serial.println("[HTTP] POST " + url);
  Serial.println("[HTTP] Payload: " + json);

  httpCodeOut = http.POST(json);
  respOut = http.getString();
  http.end();

  return (httpCodeOut >= 200 && httpCodeOut < 300);
}

void sendTemperature(float temp) {
  if (!ensureWifiConnected()) {
    lcdShow("WiFi error", "No connection");
    return;
  }

  String json = "{";
  json += "\"sensorId\":\"" + String(TEMP_SENSOR_ID) + "\",";
  json += "\"value\":" + String(temp, 1);
  json += "}";

  const int maxAttempts = 3;
  for (int attempt = 1; attempt <= maxAttempts; attempt++) {
    int code = 0;
    String resp;

    bool ok = postJson(String(TEMP_POST_URL), json, code, resp);

    Serial.printf("[TEMP] Attempt %d -> %d\n", attempt, code);
    if (resp.length()) Serial.println(resp);

    if (ok) {
      lcd.setCursor(0, 1);
      lcd.print("                ");
      lcd.setCursor(0, 1);
      lcd.print("Sent OK");
      return;
    }

    if (code == 429 || code == 500 || code == 502 || code == 503 || code == 504) {
      lcdShow("HTTP retry", "code " + String(code));
      delay(800);
      continue;
    }

    lcdShow("HTTP error", "code " + String(code));
    return;
  }

  lcdShow("Send failed", "after retries");
}

void setup() {
  Serial.begin(115200);

  lcd.init();
  lcd.backlight();
  lcdShow("Booting...", "");

  dht.setup(DHT_PIN, DHTesp::DHT22);

  if (ensureWifiConnected()) lcdShow("Ready", "Waiting...");
  else lcdShow("WiFi error", "Waiting...");
}

void loop() {

  if (millis() - lastTempSend >= TEMP_SEND_INTERVAL_MS) {
    lastTempSend = millis();

    TempAndHumidity data = dht.getTempAndHumidity();

    if (isnan(data.temperature)) {
      Serial.println("[DHT] temperature is NaN, skip");
      lcdShow("DHT error", "NaN");
      return;
    }


    lcd.setCursor(0, 0);
    lcd.print("                ");
    lcd.setCursor(0, 0);
    String line = "Temp: " + String(data.temperature, 1) + (char)223 + "C";
    lcd.print(line.substring(0, 16));

    sendTemperature(data.temperature);
  }
}
