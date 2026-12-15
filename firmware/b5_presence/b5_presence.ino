/*
 * B5 – Giám sát nhiệt ẩm + điều khiển quạt theo nhiệt độ VÀ có người (nhóm 4)
 *
 * Phát triển từ B4 (b4_fan_control.ino). Thêm:
 *   - Nhận trạng thái có người từ Raspberry Pi 4 qua topic iotfrontier/presence
 *     (Pi chạy YOLO trên hình camera IP)
 *   - Quạt BẬT khi nhiệt độ >= T_ON VÀ có người
 *     Quạt TẮT khi nhiệt độ <= T_OFF HOẶC vắng người
 *   - Không rõ có người hay không (Pi/camera hỏng, mất MQTT, quá 60 s không có tin)
 *     -> tự quay về chỉ xét nhiệt độ như B4 (YC08)
 *
 * Mạch giữ nguyên như B4: DHT22 ở G27, relay ở G26.
 * Thư viện: PubSubClient (Nick O'Leary), DHT sensor library for ESPx (beegee_tokyo)
 */
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>

// ================== CẤU HÌNH – CHÉP TỪ BẢN B4 ĐANG CHẠY ==================
const char* WIFI_SSID = "TEN_WIFI";
const char* WIFI_PASS = "MAT_KHAU_WIFI";
const char* MQTT_HOST = "192.168.1.30";   // IP của Raspberry Pi 4 (broker chuyển sang Pi)
const uint16_t MQTT_PORT = 1883;

#define TEST_MODE 0   // 1 = nhiệt độ giả để thử YC07 mà không cần làm nóng cảm biến

const int  DHT_PIN   = 27;
const int  RELAY_PIN = 26;
const bool RELAY_ACTIVE_LOW = false;  // để giống giá trị đang chạy đúng ở B4

const float    T_ON     = 30.0;
const float    T_OFF    = 29.0;
const uint32_t READ_MS  = 3000;
const uint32_t RETRY_MS = 5000;
const int      MAX_ERR  = 3;
const uint32_t PRESENCE_STALE_MS = 60000;  // quá 60 s không nhận tin từ Pi -> coi là không rõ

const char* TOPIC_TEMP     = "iotfrontier/temperature";
const char* TOPIC_HUM      = "iotfrontier/humidity";
const char* TOPIC_FAN      = "iotfrontier/fan";
const char* TOPIC_STATUS   = "iotfrontier/status";
const char* TOPIC_MODE     = "iotfrontier/mode";
const char* TOPIC_PRESENCE = "iotfrontier/presence";
// ========================================================================

enum Presence { P_UNKNOWN, P_YES, P_NO };

WiFiClient   net;
PubSubClient mqtt(net);
DHTesp       dht;

bool     fanOn        = false;
bool     sensorError  = false;
int      errCount     = 0;
uint32_t lastRead     = 0;
uint32_t lastRetry    = 0;
bool     wifiWasUp    = false;
Presence presenceMsg  = P_UNKNOWN;
uint32_t lastPresence = 0;

#if TEST_MODE
// Chuỗi thử YC07: giữ mỗi giá trị 4 lần đọc (~12 s) để kịp đổi trạng thái người bằng tay
const float FAKE_T[] = {28.0, 31.0, 31.0, 28.0};
const int   FAKE_N   = sizeof(FAKE_T) / sizeof(FAKE_T[0]);
int         fakeTick = 0;
#endif

const char* presenceText(Presence p) {
  return p == P_YES ? "CO" : (p == P_NO ? "KHONG" : "?");
}

// Trạng thái có người đang dùng để điều khiển: tin quá cũ thì coi như không rõ
Presence currentPresence() {
  if (presenceMsg != P_UNKNOWN && millis() - lastPresence > PRESENCE_STALE_MS) return P_UNKNOWN;
  return presenceMsg;
}

void setFan(bool on) {
  fanOn = on;
  bool level = RELAY_ACTIVE_LOW ? !on : on;
  digitalWrite(RELAY_PIN, level ? HIGH : LOW);
}

void publishState() {
  if (!mqtt.connected()) return;
  mqtt.publish(TOPIC_FAN, fanOn ? "ON" : "OFF", true);
  mqtt.publish(TOPIC_STATUS, sensorError ? "SENSOR_ERROR" : "OK", true);
  mqtt.publish(TOPIC_MODE, currentPresence() == P_UNKNOWN ? "CHI_NHIET_DO" : "NHIET_DO_VA_NGUOI", true);
}

// Nhận tin từ Pi: CO_NGUOI / KHONG_CO_NGUOI / KHONG_RO
void onMessage(char* topic, byte* payload, unsigned int len) {
  if (strcmp(topic, TOPIC_PRESENCE) != 0) return;
  char msg[24];
  unsigned int n = len < sizeof(msg) - 1 ? len : sizeof(msg) - 1;
  memcpy(msg, payload, n);
  msg[n] = '\0';

  Presence p = P_UNKNOWN;
  if (strcmp(msg, "CO_NGUOI") == 0) p = P_YES;
  else if (strcmp(msg, "KHONG_CO_NGUOI") == 0) p = P_NO;

  if (p != presenceMsg) Serial.printf("[AI] Nguoi trong phong: %s (%s)\n", presenceText(p), msg);
  presenceMsg  = p;
  lastPresence = millis();
}

void checkWifi() {
  bool up = (WiFi.status() == WL_CONNECTED);
  if (up && !wifiWasUp) {
    Serial.print("[WiFi] Da ket noi, IP: ");
    Serial.println(WiFi.localIP());
  } else if (!up && wifiWasUp) {
    Serial.println("[WiFi] Mat ket noi, ESP32 tu ket noi lai");
  }
  wifiWasUp = up;
}

void tryMqtt() {
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED) return;
  uint32_t now = millis();
  if (now - lastRetry < RETRY_MS) return;
  lastRetry = now;

  String id = "ESP32-nhom4-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  Serial.print("[MQTT] Dang ket noi... ");
  if (mqtt.connect(id.c_str())) {
    Serial.println("OK");
    mqtt.subscribe(TOPIC_PRESENCE);   // nhận trạng thái có người từ Pi
    publishState();
  } else {
    Serial.printf("loi rc=%d, thu lai sau %lu s\n", mqtt.state(), (unsigned long)(RETRY_MS / 1000));
  }
}

bool readSensor(float &t, float &h) {
#if TEST_MODE
  t = FAKE_T[(fakeTick / 4) % FAKE_N];
  h = 60.0;
  fakeTick++;
  return true;
#else
  TempAndHumidity d = dht.getTempAndHumidity();
  if (dht.getStatus() != DHTesp::ERROR_NONE || isnan(d.temperature) || isnan(d.humidity)) return false;
  t = d.temperature;
  h = d.humidity;
  return true;
#endif
}

void controlStep() {
  float t, h;

  if (!readSensor(t, h)) {
    errCount++;
    Serial.printf("[DHT] Doc loi (%d/%d): %s\n", errCount, MAX_ERR, dht.getStatusString());
    if (errCount >= MAX_ERR && !sensorError) {
      sensorError = true;
      setFan(false);
      Serial.println("[DHT] SENSOR_ERROR -> tat quat");
    }
    publishState();
    return;
  }
  if (sensorError) Serial.println("[DHT] Co mau hop le tro lai");
  errCount    = 0;
  sensorError = false;

  // Không rõ có người thì vẫn cho phép quạt chạy theo nhiệt độ (giống B4)
  Presence p    = currentPresence();
  bool allowFan = (p != P_NO);

  if (!fanOn && t >= T_ON && allowFan) {
    setFan(true);
  } else if (fanOn && (t <= T_OFF || !allowFan)) {
    setFan(false);
  }

  Serial.printf("T=%.2f C  H=%.2f %%RH  nguoi=%s  quat=%s  mqtt=%s\n",
                t, h, presenceText(p), fanOn ? "BAT" : "TAT", mqtt.connected() ? "ok" : "mat");

  if (mqtt.connected()) {
    mqtt.publish(TOPIC_TEMP, String(t, 2).c_str());
    mqtt.publish(TOPIC_HUM, String(h, 2).c_str());
    publishState();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  setFan(false);
  dht.setup(DHT_PIN, DHTesp::DHT22);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
  mqtt.setSocketTimeout(2);

  Serial.println();
  Serial.println(TEST_MODE ? "B5 khoi dong (TEST_MODE), quat TAT" : "B5 khoi dong, quat TAT");
}

void loop() {
  checkWifi();
  tryMqtt();
  mqtt.loop();

  if (millis() - lastRead >= READ_MS) {
    lastRead = millis();
    controlStep();
  }
}
