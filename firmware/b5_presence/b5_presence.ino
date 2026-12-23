#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

// ================ CONFIGURATION ================
// Dien lai SSID, mat khau va IP LAN cua Pi truoc khi nap.
const char* WIFI_SSID = "iPhone";
const char* WIFI_PASS = "tienanh244k";
const char* MQTT_HOST = "172.20.10.4";
const uint16_t MQTT_PORT = 1883;

// Topic heartbeat moi; khong su dung lai lenh ON retained cu.
const char* TOPIC_PRESENCE  = "phong/quat/heartbeat";
const char* TOPIC_TELEMETRY = "home/room/telemetry";
const unsigned long PRESENCE_TIMEOUT_MS = 5000;
const unsigned long DHT_INTERVAL_MS = 3000;
const unsigned long MQTT_RETRY_MS = 3000;

const int DHT_PIN = 23;
const int RELAY_PIN = 32;
const bool RELAY_ACTIVE_LOW = false;
const int OLED_SDA = 19;
const int OLED_SCL = 18;
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

const bool USE_TEMP_CONTROL = true;
const float T_ON = 18.0;
const float T_OFF = 16.0;
// Neu nhom da hieu chinh DHT22, dien offset da xac minh (gia tri sua = gia tri do - bias).
const float TEMP_BIAS = 0.0;
const float HUM_BIAS = 0.0;

WiFiClient espClient;
PubSubClient mqtt(espClient);
DHTesp dht;
bool fanState = false, hasPerson = false, presenceValid = false;
bool lastSensorOk = false, oledOk = false;
float lastTemp = 0.0, lastHum = 0.0;
unsigned long lastRead = 0, lastMqttRetry = 0, lastPresenceRx = 0;

void setFan(bool on) {
  fanState = on;
  digitalWrite(RELAY_PIN, on ? (RELAY_ACTIVE_LOW ? LOW : HIGH)
                            : (RELAY_ACTIVE_LOW ? HIGH : LOW));
}

bool presenceFresh() {
  return presenceValid &&
         (unsigned long)(millis() - lastPresenceRx) < PRESENCE_TIMEOUT_MS;
}

void updateOLED(float t, float h, bool sensorOk) {
  if (!oledOk) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("IOT FAN | ");
  display.print(mqtt.connected() ? "MQTT:OK" : "MQTT:ERR");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
  if (!sensorOk) {
    display.setTextSize(2);
    display.setCursor(0, 22);
    display.println("DHT ERROR!");
    display.setTextSize(1);
    display.setCursor(0, 48);
    display.println("Quat: TAT");
  } else {
    display.setTextSize(2);
    display.setCursor(0, 16);
    display.printf("%.1fC %.0f%%", t, h);
    display.setTextSize(1);
    display.setCursor(0, 40);
    if (!presenceFresh()) display.println("AI: MAT TIN HIEU");
    else display.printf("Nguoi: %s", hasPerson ? "CO" : "KHONG");
    display.setCursor(0, 53);
    display.printf("Quat : %s", fanState ? "BAT (ON)" : "TAT (OFF)");
  }
  display.display();
}

void applyFanLogic(float t, bool sensorOk) {
  // Fail-safe: mac dinh tat khi mat ket noi hoac khong con heartbeat moi.
  if (WiFi.status() != WL_CONNECTED || !mqtt.connected() ||
      !presenceFresh() || !sensorOk || !hasPerson) {
    setFan(false);
    return;
  }
  if (!USE_TEMP_CONTROL) {
    setFan(true);
  } else {
    if (!fanState && t >= T_ON) setFan(true);
    else if (fanState && t <= T_OFF) setFan(false);
  }
}

void invalidatePresence(const char* reason) {
  bool changed = presenceValid || hasPerson || fanState;
  presenceValid = false;
  hasPerson = false;
  setFan(false);
  if (changed) {
    Serial.printf("[FAIL-SAFE] %s -> TAT QUAT\n", reason);
    updateOLED(lastTemp, lastHum, lastSensorOk);
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (String(topic) != TOPIC_PRESENCE) return;
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  msg.toUpperCase();
  if (msg != "ON" && msg != "OFF" && msg != "1" && msg != "0") {
    Serial.println("[MQTT] Payload khong hop le; khong gia han timeout");
    return;
  }
  bool previous = hasPerson;
  bool previousValid = presenceValid;
  hasPerson = (msg == "ON" || msg == "1");
  lastPresenceRx = millis();
  presenceValid = true; // OFF cung la heartbeat hop le.
  applyFanLogic(lastTemp, lastSensorOk);
  if (!previousValid || hasPerson != previous) {
    Serial.printf("[PI4] Presence=%s | Fan=%s\n",
                  hasPerson ? "ON" : "OFF", fanState ? "ON" : "OFF");
  }
  updateOLED(lastTemp, lastHum, lastSensorOk);
}

void reconnectMQTT() {
  if (mqtt.connected()) return;
  if ((unsigned long)(millis() - lastMqttRetry) < MQTT_RETRY_MS) return;
  lastMqttRetry = millis();
  // Khong khoi phuc trang thai ON cu khi ket noi lai.
  invalidatePresence("MQTT disconnected");
  String clientId = "ESP32-Fan-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  if (mqtt.connect(clientId.c_str())) {
    if (mqtt.subscribe(TOPIC_PRESENCE)) {
      Serial.println("[MQTT] Connected; wait for fresh heartbeat");
    } else {
      mqtt.disconnect();
      Serial.println("[MQTT] Subscribe failed");
    }
  } else {
    Serial.printf("[MQTT] Connect failed rc=%d\n", mqtt.state());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  setFan(false);
  dht.setup(DHT_PIN, DHTesp::DHT22);
  Wire.begin(OLED_SDA, OLED_SCL);
  oledOk = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!oledOk) Serial.println("[OLED] Not found");
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS); // Khong blocking cho Wi-Fi.
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  mqtt.setSocketTimeout(2);
  lastMqttRetry = millis() - MQTT_RETRY_MS;
  updateOLED(0, 0, false);
}

void loop() {
  // Kiem tra timeout o moi vong lap, khong doi chu ky DHT22.
  if (WiFi.status() != WL_CONNECTED) {
    invalidatePresence("WiFi disconnected");
    if (espClient.connected()) espClient.stop();
  } else if (!mqtt.connected()) {
    invalidatePresence("MQTT disconnected");
    reconnectMQTT();
  } else {
    if (presenceValid && !presenceFresh())
      invalidatePresence("Pi heartbeat timeout");
    mqtt.loop();
    if (!mqtt.connected())
      invalidatePresence("MQTT disconnected");
    else if (presenceValid && !presenceFresh())
      invalidatePresence("Pi heartbeat timeout");
  }

  if ((unsigned long)(millis() - lastRead) >= DHT_INTERVAL_MS) {
    lastRead = millis();
    TempAndHumidity data = dht.getTempAndHumidity();
    if (dht.getStatus() != DHTesp::ERROR_NONE ||
        isnan(data.temperature) || isnan(data.humidity)) {
      lastSensorOk = false;
      setFan(false);
      Serial.println("[DHT] Sensor error -> OFF");
      updateOLED(0, 0, false);
      return;
    }
    lastSensorOk = true;
    lastTemp = data.temperature - TEMP_BIAS;
    lastHum = constrain(data.humidity - HUM_BIAS, 0.0f, 100.0f);
    applyFanLogic(lastTemp, true);
    Serial.printf("T=%.2f C | H=%.2f %% | AI=%s | Nguoi=%s | Quat=%s\n",
                  lastTemp, lastHum, presenceFresh() ? "OK" : "LOST",
                  hasPerson ? "CO" : "KHONG", fanState ? "BAT" : "TAT");
    updateOLED(lastTemp, lastHum, true);
    if (mqtt.connected()) {
      char json[180];
      snprintf(json, sizeof(json),
               "{\"temp\":%.2f,\"hum\":%.2f,\"person\":%d,\"fan\":%d,\"ai_online\":%d}",
               lastTemp, lastHum, hasPerson ? 1 : 0, fanState ? 1 : 0,
               presenceFresh() ? 1 : 0);
      mqtt.publish(TOPIC_TELEMETRY, json);
    }
  }
}
