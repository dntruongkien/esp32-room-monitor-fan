#!/usr/bin/env python3
"""
Phát hiện người trong phòng từ camera IP (RTSP) bằng YOLO trên Raspberry Pi 4,
rồi gửi kết quả qua MQTT để ESP32 quyết định bật/tắt quạt.

Nhóm 4 – Giám sát nhiệt độ, độ ẩm và điều khiển quạt bằng ESP32.

Topic gửi đi (đều có cờ retain):
  iotfrontier/presence        CO_NGUOI | KHONG_CO_NGUOI | KHONG_RO
  iotfrontier/presence/count  số người thấy trong khung hình gần nhất
  iotfrontier/camera          ONLINE | OFFLINE

Chạy thử:
  RTSP_URL='rtsp://user:pass@192.168.1.20:554/stream2' python presence_detector.py --show
  python presence_detector.py --rtsp 0            # dùng webcam USB cắm vào Pi
"""
import os
import time
import threading
import cv2
import paho.mqtt.client as mqtt
from ultralytics import YOLO

# Ép FFmpeg đọc RTSP qua TCP cho ổn định
os.environ["OPENCV_FFMPEG_CAPTURE_OPTIONS"] = "rtsp_transport;tcp"

# --- CẤU HÌNH ---
RTSP_URL = "rtsp://admin:Tankkk244@%40@172.20.10.6:8000/h264/ch1/sub/av_stream"  # Sửa IP nếu camera đổi IP
MODEL_PATH = "/home/ducanh/yolo11n_ncnn_model"

MQTT_BROKER = "127.0.0.1"      # Chạy Mosquitto ngay trên Pi 4
MQTT_PORT = 1883
MQTT_TOPIC = "phong/quat"      # Topic ESP32 sẽ lắng nghe

CONF_THRESHOLD = 0.55          # Ngưỡng tin cậy (0.55 - 0.65)
DETECT_INTERVAL = 0.5          # Chạy AI mỗi 0.5 giây để Pi chạy mát
ON_DELAY = 1                   # Có người liên tục 3 giây -> BẬT
OFF_DELAY = 3                 # Không có người liên tục 60 giây -> TẮT
SHOW_VIDEO = True              # Đổi thành False nếu chạy qua SSH không có màn hình


class RTSPCamera:
    def __init__(self, url):
        self.url = url
        self.cap = cv2.VideoCapture(self.url, cv2.CAP_FFMPEG)
        self.frame = None
        self.running = True
        self.thread = threading.Thread(target=self._update, daemon=True)
        self.thread.start()

    def _update(self):
        while self.running:
            ret, frame = self.cap.read()
            if ret:
                self.frame = frame
            else:
                time.sleep(2)
                self.cap.release()
                self.cap = cv2.VideoCapture(self.url, cv2.CAP_FFMPEG)

    def read(self):
        return self.frame

    def stop(self):
        self.running = False
        self.cap.release()


def connect_mqtt():
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
    client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
    client.loop_start()
    return client


def main():
    print("Đang kết nối MQTT broker...")
    mqtt_client = connect_mqtt()

    print("Đang tải mô hình NCNN...")
    model = YOLO(MODEL_PATH, task="detect")
    cam = RTSPCamera(RTSP_URL)

    fan_is_on = False
    person_seen_since = None
    no_person_since = None
    last_detect_time = 0
    person_count = 0
    boxes = []

    print("Hệ thống đang chạy. Nhấn 'q' trên cửa sổ video hoặc Ctrl+C để dừng.")
    try:
        while True:
            frame = cam.read()
            if frame is None:
                time.sleep(0.1)
                continue

            now = time.time()

            # Chạy nhận diện định kỳ để không quá tải CPU Pi 4
            if now - last_detect_time >= DETECT_INTERVAL:
                last_detect_time = now
                results = model.predict(
                    frame, classes=[0], conf=CONF_THRESHOLD, imgsz=320, verbose=False
                )
                boxes = results[0].boxes
                person_count = len(boxes)

                if person_count > 0:
                    no_person_since = None
                    if person_seen_since is None:
                        person_seen_since = now
                    elif not fan_is_on and (now - person_seen_since >= ON_DELAY):
                        fan_is_on = True
                        mqtt_client.publish(MQTT_TOPIC, "ON", retain=True)
                        print(">>> [MQTT] Đã gửi lệnh: ON")
                else:
                    person_seen_since = None
                    if no_person_since is None:
                        no_person_since = now
                    elif fan_is_on and (now - no_person_since >= OFF_DELAY):
                        fan_is_on = False
                        mqtt_client.publish(MQTT_TOPIC, "OFF", retain=True)
                        print(">>> [MQTT] Đã gửi lệnh: OFF")

                print(f"Số người: {person_count} | Quạt: {'BẬT' if fan_is_on else 'TẮT'}")

            # Vẽ khung và hiện cửa sổ video trực tiếp
            if SHOW_VIDEO:
                display = frame.copy()
                for b in boxes:
                    x1, y1, x2, y2 = map(int, b.xyxy[0])
                    conf = float(b.conf[0])
                    cv2.rectangle(display, (x1, y1), (x2, y2), (0, 255, 0), 2)
                    cv2.putText(
                        display,
                        f"Person {conf:.2f}",
                        (x1, max(20, y1 - 8)),
                        cv2.FONT_HERSHEY_SIMPLEX,
                        0.6,
                        (0, 255, 0),
                        2,
                    )

                status_text = f"Nguoi: {person_count} | Quat: {'BAT' if fan_is_on else 'TAT'}"
                color = (0, 255, 0) if fan_is_on else (0, 0, 255)
                cv2.putText(display, status_text, (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.8, color, 2)

                cv2.imshow("Camera IP - Nhan dien nguoi", display)
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break
            else:
                time.sleep(0.05)

    except KeyboardInterrupt:
        print("Đang dừng hệ thống...")
    finally:
        cam.stop()
        mqtt_client.loop_stop()
        mqtt_client.disconnect()
        if SHOW_VIDEO:
            cv2.destroyAllWindows()


if __name__ == "__main__":
    main()

