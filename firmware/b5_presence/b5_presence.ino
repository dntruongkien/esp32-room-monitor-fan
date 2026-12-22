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
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ================= CẤU HÌNH MẠNG & MQTT =================
const char* WIFI_SSID = "iPhone";
const char* WIFI_PASS = "tienanh244k";
const char* MQTT_HOST = "172.20.10.4"; // IP của Raspberry Pi 4 trên Hotspot iPhone
const uint16_t MQTT_PORT = 1883;

// Khớp với MQTT_TOPIC trong detect_mqtt_view.py trên Pi 4
const char* TOPIC_PRESENCE  = "phong/quat";
const char* TOPIC_TELEMETRY = "home/room/telemetry";

// ================= CẤU HÌNH PHẦN CỨNG =================
const int DHT_PIN   = 23;
const int RELAY_PIN = 32;
const bool RELAY_ACTIVE_LOW = false; // false: HIGH bật quạt; true: LOW bật quạt

const int OLED_SDA = 19;
const int OLED_SCL = 18;
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Ngưỡng nhiệt độ (nếu muốn chỉ bật/tắt theo AI bỏ qua nhiệt độ, đặt USE_TEMP_CONTROL = false)
const bool  USE_TEMP_CONTROL = true;
const float T_ON  = 18.0;
const float T_OFF = 16.0;

// ================= HIỆU CHỈNH OFFSET DHT22 =================
// x_corr = x - Bias_cal (tính từ tập mẫu đối chiếu với ATuMan TH Mini)
const float TEMP_OFFSET = 0.56; // Bias nhiệt độ (°C)
const float HUM_OFFSET  = 1.40; // Bias độ ẩm (điểm %RH)

// ================= BIẾN TOÀN CỤC =================
WiFiClient espClient;
PubSubClient mqtt(espClient);
DHTesp dht;

bool fanState = false;
bool hasPerson = false;
float lastTemp = 0.0;
float lastHum  = 0.0;
bool lastSensorOk = false;

unsigned long lastRead = 0;
unsigned long lastMqttRetry = 0;

// Điều khiển Relay bật/tắt quạt
void setFan(bool on) {
  fanState = on;
  int level = on ? (RELAY_ACTIVE_LOW ? LOW : HIGH) : (RELAY_ACTIVE_LOW ? HIGH : LOW);
  digitalWrite(RELAY_PIN, level);
}

// Cập nhật giao diện màn hình OLED SSD1306
void updateOLED(float t, float h, bool sensorOk) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Tiêu đề trên cùng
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
    display.println("Quat da tat an toan");
  } else {
    // Nhiệt độ & Độ ẩm (đã hiệu chỉnh)
    display.setTextSize(2);
    display.setCursor(0, 16);
    display.printf("%.1fC %.0f%%", t, h);

    // Trạng thái Người & Quạt
    display.setTextSize(1);
    display.setCursor(0, 40);
    display.printf("Nguoi: %s", hasPerson ? "CO" : "KHONG");

    display.setCursor(0, 53);
    display.printf("Quat : %s", fanState ? "BAT (ON)" : "TAT (OFF)");
  }

  display.display();
}

// Logic điều khiển quạt kết hợp AI + trễ nhiệt (Hysteresis)
void applyFanLogic(float t, bool sensorOk) {
  if (!sensorOk && USE_TEMP_CONTROL) {
    setFan(false);
    return;
  }

  if (!hasPerson) {
    setFan(false);
  } else if (!USE_TEMP_CONTROL) {
    setFan(true);
  } else {
    if (!fanState && t >= T_ON) setFan(true);
    else if (fanState && t <= T_OFF) setFan(false);
  }
}

// Nhận lệnh có người/không người từ topic 'phong/quat'
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();
  msg.toUpperCase();

  if (String(topic) == TOPIC_PRESENCE) {
    if (msg == "ON" || msg == "1") {
      hasPerson = true;
    } else if (msg == "OFF" || msg == "0") {
      hasPerson = false;
    }
    Serial.printf("[PI4] Nhan '%s' -> %s\n", msg.c_str(), hasPerson ? "CO NGUOI" : "KHONG CO NGUOI");

    // Phản hồi ngay lập tức khi có lệnh mới từ Pi 4
    applyFanLogic(lastTemp, lastSensorOk);
    updateOLED(lastTemp, lastHum, lastSensorOk);
  }
}

// Tự động kết nối lại MQTT mỗi 3 giây (không làm treo OLED)
void reconnectMQTT() {
  if (mqtt.connected()) return;
  if (millis() - lastMqttRetry < 3000) return;
  lastMqttRetry = millis();

  String clientId = "ESP32-Fan-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  Serial.print("[MQTT] Dang ket noi toi Pi 4... ");
  if (mqtt.connect(clientId.c_str())) {
    mqtt.subscribe(TOPIC_PRESENCE);
    Serial.println("OK! Da subscribe 'phong/quat'");
  } else {
    Serial.printf("Loi rc=%d\n", mqtt.state());
  }
}

    void setup() {
      Serial.begin(115200);
      pinMode(RELAY_PIN, OUTPUT);
      setFan(false);
      dht.setup(DHT_PIN, DHTesp::DHT22);

      // Khởi tạo I2C và OLED
      Wire.begin(OLED_SDA, OLED_SCL);
      if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        Serial.println("[OLED] Khong tim thay man hinh OLED (dia chi 0x3C)!");
      } else {
        display.clearDisplay();
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 20);
        display.println("Dang ket noi WiFi...");
        display.display();
      }

      WiFi.begin(WIFI_SSID, WIFI_PASS);
      while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
      }
      Serial.printf("\n[WiFi] Da ket noi! IP ESP32: %s\n", WiFi.localIP().toString().c_str());

      mqtt.setServer(MQTT_HOST, MQTT_PORT);
      mqtt.setCallback(mqttCallback);
    }

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!mqtt.connected()) {
      reconnectMQTT();
    }
    mqtt.loop();
  }

  if (millis() - lastRead >= 3000) {
    lastRead = millis();
    TempAndHumidity data = dht.getTempAndHumidity();

    if (dht.getStatus() != DHTesp::ERROR_NONE || isnan(data.temperature)) {
      lastSensorOk = false;
      Serial.println("[DHT] Loi cam bien -> Tat quat an toan");
      setFan(false);
      updateOLED(0, 0, false);
      return;
    }

    lastSensorOk = true;
    // Áp dụng bù offset theo công thức x_corr = x - Bias_cal
    lastTemp = data.temperature - TEMP_OFFSET;
    lastHum  = data.humidity - HUM_OFFSET;
    // Chặn biên độ ẩm trong khoảng 0 - 100%
    if (lastHum < 0.0)   lastHum = 0.0;
    if (lastHum > 100.0) lastHum = 100.0;

    applyFanLogic(lastTemp, true);

    Serial.printf("T=%.2f C (raw %.2f) | H=%.2f %% (raw %.2f) | Nguoi=%s | Quat=%s\n",
                  lastTemp, data.temperature, lastHum, data.humidity,
                  hasPerson ? "CO" : "KHONG", fanState ? "BAT" : "TAT");

    updateOLED(lastTemp, lastHum, true);

    // Gửi dữ liệu đã hiệu chỉnh lên Node-RED nếu MQTT đang kết nối
    if (mqtt.connected()) {
      char json[160];
      snprintf(json, sizeof(json), "{\"temp\":%.2f,\"hum\":%.2f,\"person\":%d,\"fan\":%d}",
               lastTemp, lastHum, hasPerson ? 1 : 0, fanState ? 1 : 0);
      mqtt.publish(TOPIC_TELEMETRY, json);
    }
  }
}
