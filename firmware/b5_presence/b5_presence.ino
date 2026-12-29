/*
 * B5 - Giam sat nhiet am + dieu khien quat theo nhiet do VA co nguoi (nhom 4)
 *
 * Quat BAT khi co nguoi va nhiet do >= T_ON.
 * Quat TAT khi vang nguoi, nhiet do <= T_OFF, DHT22 loi, mat Wi-Fi/MQTT,
 * hoac qua 5 s khong co tin moi tu Pi.
 *
 * Chan: DHT22 = GPIO23, relay = GPIO32, OLED SDA = GPIO19, SCL = GPIO18.
 * Thu vien: PubSubClient, DHT sensor library for ESPx, Adafruit SSD1306, Adafruit GFX.
 * Cac ma P03, P05... trong chu thich la ma bai bao o phan khao sat.
 */
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

// ================= CONFIG =================
// Kiem tra Wi-Fi va IP cua Pi truoc khi nap.
const char* WIFI_SSID = "iPhone";
const char* WIFI_PASS = "***********";
const char* MQTT_HOST = "172.20.10.4";   // IP cua Raspberry Pi 4 (go: hostname -I)
const uint16_t MQTT_PORT = 1883;

const char* TOPIC_PRESENCE = "phong/quat/heartbeat";
const char* TOPIC_TELEMETRY = "home/room/telemetry";

const unsigned long PRESENCE_TIMEOUT_MS = 5000;
const unsigned long DHT_INTERVAL_MS = 3000;
const unsigned long MQTT_RETRY_MS = 3000;

const int DHT_PIN = 23, RELAY_PIN = 32;
const int OLED_SDA = 19, OLED_SCL = 18;
const bool RELAY_ACTIVE_LOW = false;
const bool USE_TEMP_CONTROL = true;

const float T_ON = 18.0, T_OFF = 16.0;   // >= 18 bat, <= 16 tat, o giua giu nguyen
const float TEMP_BIAS = 0.0, HUM_BIAS = 0.0;

// Nguong phat hien loi cam bien
const float MAX_TEMP_JUMP = 3.0, MAX_HUM_JUMP = 15.0;
const int STUCK_LIMIT = 200, ERROR_LIMIT = 3;
const unsigned long SAMPLE_STALE_MS = 15000;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
WiFiClient espClient;
PubSubClient mqtt(espClient);
DHTesp dht;

// ================= VARIABLES =================
bool fanState = false, hasPerson = false, presenceValid = false;
bool lastSensorOk = false, oledOk = false, hasSample = false;
bool spikePending = false, stuckWarning = false;

float lastTemp = 0, lastHum = 0;
float prevTemp = 0, prevHum = 0;
float pendingTemp = 0, pendingHum = 0;

unsigned long lastRead = 0, lastMqttRetry = 0, lastPresenceRx = 0;
unsigned long lastValidTime = 0, pendingTime = 0;
unsigned long errorCount = 0, totalErrors = 0;
int stuckCount = 0;

// ================= FAN CONTROL =================
void setFan(bool on) {
  fanState = on;
  digitalWrite(RELAY_PIN, on != RELAY_ACTIVE_LOW ? HIGH : LOW);
}

bool presenceFresh() {
  return presenceValid &&
         millis() - lastPresenceRx < PRESENCE_TIMEOUT_MS;
}

void applyFanLogic(float t, bool sensorOk) {
  if (WiFi.status() != WL_CONNECTED || !mqtt.connected() ||
      !presenceFresh() || !sensorOk || !hasPerson) {
    setFan(false);
    return;
  }
  if (!USE_TEMP_CONTROL) setFan(true);
  else if (!fanState && t >= T_ON) setFan(true);
  else if (fanState && t <= T_OFF) setFan(false);
}

// ================= OLED =================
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

// ================= AI HEARTBEAT =================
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

  if (msg != "ON" && msg != "OFF" && msg != "1" && msg != "0")
    return;

  bool previous = hasPerson, previousValid = presenceValid;
  hasPerson = (msg == "ON" || msg == "1");
  lastPresenceRx = millis();
  presenceValid = true;
  applyFanLogic(lastTemp, lastSensorOk);

  if (!previousValid || hasPerson != previous) {
    Serial.printf("[PI4] Presence=%s | Fan=%s\n",
                  hasPerson ? "ON" : "OFF", fanState ? "ON" : "OFF");
  }
  updateOLED(lastTemp, lastHum, lastSensorOk);
}

// ================= MQTT RECONNECT =================
void reconnectMQTT() {
  if (mqtt.connected() || millis() - lastMqttRetry < MQTT_RETRY_MS)
    return;

  lastMqttRetry = millis();
  invalidatePresence("MQTT disconnected");
  String clientId = "ESP32-Fan-" + String((uint32_t)ESP.getEfuseMac(), HEX);

  if (mqtt.connect(clientId.c_str())) {
    if (mqtt.subscribe(TOPIC_PRESENCE))
      Serial.println("[MQTT] Connected; wait for heartbeat");
    else mqtt.disconnect();
  } else {
    Serial.printf("[MQTT] Connect failed rc=%d\n", mqtt.state());
  }
}

// ================= SENSOR ERROR - P05, P07 =================
void sensorError(const char* reason) {
  errorCount++;
  totalErrors++;
  lastSensorOk = false;
  stuckCount = 0;
  stuckWarning = false;
  setFan(false);

  Serial.printf("[DHT] %s | Consecutive=%lu | Total=%lu\n",
                reason, errorCount, totalErrors);

  if (errorCount == ERROR_LIMIT)
    Serial.println("[WARNING] Loi cam bien keo dai");

  if (hasSample)
    Serial.printf("Last valid sample: %lu ms ago\n",
                  millis() - lastValidTime);

  updateOLED(0, 0, false);
}

// ================= SPIKE DETECTION - P06 =================
bool checkSpike(float t, float h) {
  if (!hasSample || millis() - lastValidTime >= SAMPLE_STALE_MS) {
    spikePending = false;
    return true;
  }

  if (fabsf(t - prevTemp) <= MAX_TEMP_JUMP &&
      fabsf(h - prevHum) <= MAX_HUM_JUMP) {
    spikePending = false;
    return true;
  }

  // Xac nhan neu hai mau moi lien tiep gan nhau
  if (spikePending && millis() - pendingTime <= 6000 &&
      fabsf(t - pendingTemp) <= 1.0f &&
      fabsf(h - pendingHum) <= 5.0f) {
    spikePending = false;
    return true;
  }

  pendingTemp = t;
  pendingHum = h;
  pendingTime = millis();
  spikePending = true;
  return false;
}

// ================= STUCK DETECTION - P06 =================
void checkStuck(float t, float h) {
  if (hasSample && lastSensorOk &&
      millis() - lastValidTime < SAMPLE_STALE_MS &&
      fabsf(t - prevTemp) < 0.05f &&
      fabsf(h - prevHum) < 0.05f) {

    if (stuckCount < STUCK_LIMIT) stuckCount++;

    if (stuckCount >= STUCK_LIMIT && !stuckWarning) {
      stuckWarning = true;
      Serial.println("[WARNING] Cam bien co dau hieu ket gia tri");
    }
  } else {
    stuckCount = 0;
    stuckWarning = false;
  }
}

// ================= READ DHT22 =================
void readSensor() {
  TempAndHumidity data = dht.getTempAndHumidity();
  float t = data.temperature, h = data.humidity;

  // Kiem tra Timeout, Checksum
  if (dht.getStatus() != DHTesp::ERROR_NONE) {
    spikePending = false;
    if (dht.getStatus() == DHTesp::ERROR_TIMEOUT)
      sensorError("TIMEOUT");
    else if (dht.getStatus() == DHTesp::ERROR_CHECKSUM)
      sensorError("CHECKSUM");
    else sensorError("UNKNOWN ERROR");
    return;
  }

  // Kiem tra NaN va vuot dai do
  if (!isfinite(t) || !isfinite(h)) {
    spikePending = false;
    sensorError("NaN");
    return;
  }

  if (t < -40 || t > 80 || h < 0 || h > 100) {
    spikePending = false;
    sensorError("OUT OF RANGE");
    return;
  }

  // Kiem tra nhay vot va ket gia tri
  if (!checkSpike(t, h)) {
    sensorError("SPIKE");
    return;
  }
  checkStuck(t, h);

  // Tu dong phuc hoi - P08
  if (errorCount > 0)
    Serial.printf("[RECOVERY] Phuc hoi sau %lu loi\n", errorCount);

  errorCount = 0;
  lastSensorOk = true;
  hasSample = true;
  lastValidTime = millis();
  prevTemp = t;
  prevHum = h;

  // Bu sai so Offset - P03
  lastTemp = t - TEMP_BIAS;
  lastHum = constrain(h - HUM_BIAS, 0.0f, 100.0f);

  applyFanLogic(lastTemp, true);
  updateOLED(lastTemp, lastHum, true);

  Serial.printf("RAW: %.2f C | %.2f %%\n", t, h);
  Serial.printf("T=%.2f C | H=%.2f %% | AI=%s | Nguoi=%s | Quat=%s\n",
                lastTemp, lastHum, presenceFresh() ? "OK" : "LOST",
                hasPerson ? "CO" : "KHONG", fanState ? "BAT" : "TAT");

  // Giu nguyen JSON Node-RED
  if (mqtt.connected()) {
    char json[180];
    snprintf(json, sizeof(json),
             "{\"temp\":%.2f,\"hum\":%.2f,\"person\":%d,"
             "\"fan\":%d,\"ai_online\":%d}",
             lastTemp, lastHum, hasPerson ? 1 : 0,
             fanState ? 1 : 0, presenceFresh() ? 1 : 0);
    mqtt.publish(TOPIC_TELEMETRY, json);
  }
}

// ================= SETUP =================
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
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  mqtt.setSocketTimeout(2);

  lastMqttRetry = millis() - MQTT_RETRY_MS;
  updateOLED(0, 0, false);
}

// ================= MAIN LOOP =================
void loop() {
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

  if (millis() - lastRead >= DHT_INTERVAL_MS) {
    lastRead = millis();
    readSensor();
  }
}
