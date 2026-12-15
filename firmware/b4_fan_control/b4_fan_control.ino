/*
 * B4 – Giám sát nhiệt độ, độ ẩm + điều khiển quạt bằng ESP32 (nhóm 4)
 *
 * Phát triển tiếp từ repo Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT
 * (giấy phép MIT, commit 99c82bb). Thay đổi so với bản gốc:
 *   - DHT22 ở GPIO27 (GPIO9 dùng cho flash), đọc 3 s/lần
 *   - Broker Mosquitto trong LAN thay cho broker.hivemq.com
 *   - Thêm relay + quạt, điều khiển 2 ngưỡng 30/29 °C (YC03)
 *   - Kết nối lại MQTT không chặn loop (YC04)
 *   - 3 lần đọc lỗi liên tiếp -> tắt quạt, báo SENSOR_ERROR (YC05)
 *
 * Thư viện: PubSubClient (Nick O'Leary), DHT sensor library for ESPx (beegee_tokyo)
 * Board: ESP32 Dev Module
 */
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>

// ================== CẤU HÌNH – SỬA CHO ĐÚNG ==================
const char* WIFI_SSID = "TEN_WIFI";
const char* WIFI_PASS = "MAT_KHAU_WIFI";
const char* MQTT_HOST = "192.168.1.10";   // IP laptop chạy Mosquitto (gõ: hostname -I)
const uint16_t MQTT_PORT = 1883;

#define TEST_MODE 0   // 1 = dùng chuỗi nhiệt độ giả để thử YC03; 0 = đọc DHT22 thật

const int  DHT_PIN   = 27;
const int  RELAY_PIN = 26;
const bool RELAY_ACTIVE_LOW = false;  // jumper relay ở High (hoặc kích qua transistor). Quạt chạy ngược -> đổi true

const float    T_ON     = 30.0;   // >= ngưỡng này thì bật quạt
const float    T_OFF    = 29.0;   // <= ngưỡng này thì tắt quạt
const uint32_t READ_MS  = 3000;   // chu kỳ đọc cảm biến (YC01)
const uint32_t RETRY_MS = 5000;   // khoảng cách giữa 2 lần thử nối lại MQTT
const int      MAX_ERR  = 3;      // số lần lỗi liên tiếp trước khi báo SENSOR_ERROR

const char* TOPIC_TEMP   = "iotfrontier/temperature";
const char* TOPIC_HUM    = "iotfrontier/humidity";
const char* TOPIC_FAN    = "iotfrontier/fan";
const char* TOPIC_STATUS = "iotfrontier/status";
// ============================================================

WiFiClient   net;
PubSubClient mqtt(net);
DHTesp       dht;

bool     fanOn       = false;
bool     sensorError = false;
int      errCount    = 0;
uint32_t lastRead    = 0;
uint32_t lastRetry   = 0;
bool     wifiWasUp   = false;

#if TEST_MODE
const float FAKE_T[] = {29.0, 30.5, 29.5, 28.5};   // chuỗi thử YC03: kỳ vọng TAT -> BAT -> BAT -> TAT
const int   FAKE_N   = sizeof(FAKE_T) / sizeof(FAKE_T[0]);
int         fakeIdx  = 0;
#endif

void setFan(bool on) {
  fanOn = on;
  bool level = RELAY_ACTIVE_LOW ? !on : on;
  digitalWrite(RELAY_PIN, level ? HIGH : LOW);
}

// Gửi trạng thái quạt và trạng thái cảm biến, có cờ retain để dashboard
// mở lên (hoặc broker chạy lại) là thấy ngay trạng thái hiện tại.
void publishState() {
  if (!mqtt.connected()) return;
  mqtt.publish(TOPIC_FAN, fanOn ? "ON" : "OFF", true);
  mqtt.publish(TOPIC_STATUS, sensorError ? "SENSOR_ERROR" : "OK", true);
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

// Thay cho reconnect() của bản gốc: mỗi lần gọi chỉ thử MỘT lần, và chỉ khi
// đã đủ RETRY_MS. Không có while, không có delay -> loop vẫn đọc cảm biến và
// điều khiển quạt trong lúc mất broker.
void tryMqtt() {
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED) return;
  uint32_t now = millis();
  if (now - lastRetry < RETRY_MS) return;
  lastRetry = now;

  String id = "ESP32-nhom4-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  Serial.print("[MQTT] Dang ket noi... ");
  if (mqtt.connect(id.c_str())) {
    Serial.println("OK");
    publishState();   // YC04: nối lại xong gửi ngay trạng thái hiện tại
  } else {
    Serial.printf("loi rc=%d, thu lai sau %lu s\n", mqtt.state(), (unsigned long)(RETRY_MS / 1000));
  }
}

bool readSensor(float &t, float &h) {
#if TEST_MODE
  t = FAKE_T[fakeIdx];
  h = 60.0;
  fakeIdx = (fakeIdx + 1) % FAKE_N;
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
      setFan(false);   // YC05: mất cảm biến -> đưa quạt về trạng thái an toàn
      Serial.println("[DHT] SENSOR_ERROR -> tat quat");
    }
    publishState();
    return;
  }

  if (sensorError) Serial.println("[DHT] Co mau hop le tro lai, tiep tuc xet nguong");
  errCount    = 0;
  sensorError = false;

  // YC03: hai ngưỡng có vùng trễ, ở giữa thì giữ nguyên trạng thái
  if (!fanOn && t >= T_ON) {
    setFan(true);
  } else if (fanOn && t <= T_OFF) {
    setFan(false);
  }

  Serial.printf("T=%.2f C  H=%.2f %%RH  quat=%s  mqtt=%s\n",
                t, h, fanOn ? "BAT" : "TAT", mqtt.connected() ? "ok" : "mat");

  if (mqtt.connected()) {
    mqtt.publish(TOPIC_TEMP, String(t, 2).c_str());
    mqtt.publish(TOPIC_HUM, String(h, 2).c_str());
    publishState();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  setFan(false);   // khởi động: quạt tắt
  dht.setup(DHT_PIN, DHTesp::DHT22);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);   // không đứng chờ ở đây
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setSocketTimeout(2);

  Serial.println();
  Serial.println(TEST_MODE ? "Khoi dong (TEST_MODE), quat TAT" : "Khoi dong, quat TAT");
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
