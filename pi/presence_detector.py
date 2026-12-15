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
import argparse
import os
import threading
import time

# RTSP qua TCP ổn định hơn UDP trong mạng Wi-Fi; phải đặt trước khi mở camera.
os.environ.setdefault("OPENCV_FFMPEG_CAPTURE_OPTIONS", "rtsp_transport;tcp")

import cv2  # noqa: E402
import paho.mqtt.client as mqtt  # noqa: E402
from ultralytics import YOLO  # noqa: E402

T_PRESENCE = "iotfrontier/presence"
T_COUNT = "iotfrontier/presence/count"
T_CAMERA = "iotfrontier/camera"
PERSON_CLASS = 0          # lớp "person" trong bộ dữ liệu COCO
FRAME_MAX_AGE = 10.0      # giây: lâu hơn mà không có khung hình mới -> coi như mất camera
HEARTBEAT = 10.0          # giây: gửi lại trạng thái để ESP32 biết Pi còn chạy


class LatestFrame:
    """Đọc camera liên tục trong luồng riêng, chỉ giữ khung hình mới nhất.

    Nếu đọc trực tiếp trong vòng lặp nhận diện, OpenCV sẽ xếp hàng các khung hình
    cũ và kết quả bị trễ dần. Luồng này luôn bỏ khung cũ, giữ khung mới nhất.
    """

    def __init__(self, source):
        self.source = int(source) if str(source).isdigit() else source
        self.lock = threading.Lock()
        self.frame = None
        self.stamp = 0.0
        threading.Thread(target=self._run, daemon=True).start()

    def _run(self):
        while True:
            cap = cv2.VideoCapture(self.source)
            if not cap.isOpened():
                print("[CAM] Khong mo duoc camera, thu lai sau 5 s")
                time.sleep(5)
                continue
            print("[CAM] Da ket noi camera")
            while True:
                ok, frame = cap.read()
                if not ok:
                    print("[CAM] Mat hinh, ket noi lai")
                    break
                with self.lock:
                    self.frame, self.stamp = frame, time.time()
            cap.release()
            time.sleep(2)

    def get(self):
        with self.lock:
            if self.frame is None:
                return None, float("inf")
            return self.frame.copy(), time.time() - self.stamp


def make_mqtt(host, port):
    try:  # paho-mqtt 2.x
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="pi-presence")
    except AttributeError:  # paho-mqtt 1.x
        client = mqtt.Client(client_id="pi-presence")
    # Script chết hoặc Pi mất mạng -> broker tự báo KHONG_RO, ESP32 quay về chỉ xét nhiệt độ.
    client.will_set(T_PRESENCE, "KHONG_RO", retain=True)
    client.reconnect_delay_set(min_delay=1, max_delay=30)
    client.connect_async(host, port, keepalive=30)
    client.loop_start()
    return client


def main():
    ap = argparse.ArgumentParser(description="Phat hien nguoi tu camera IP -> MQTT")
    ap.add_argument("--rtsp", default=os.environ.get("RTSP_URL", "0"),
                    help="URL RTSP cua camera IP, hoac 0 de dung webcam USB")
    ap.add_argument("--mqtt", default=os.environ.get("MQTT_HOST", "localhost"), help="dia chi broker")
    ap.add_argument("--port", type=int, default=1883)
    ap.add_argument("--model", default="yolov8n.pt", help="yolov8n.pt hoac thu muc yolov8n_ncnn_model")
    ap.add_argument("--imgsz", type=int, default=320, help="kich thuoc anh dua vao mo hinh")
    ap.add_argument("--conf", type=float, default=0.5, help="nguong tin cay (0-1)")
    ap.add_argument("--every", type=float, default=1.0, help="so giay giua 2 lan nhan dien")
    ap.add_argument("--timeout", type=float, default=300,
                    help="so giay khong thay nguoi thi bao vang (demo co the dat 30)")
    ap.add_argument("--show", action="store_true", help="hien cua so co khung nhan dien (can man hinh)")
    args = ap.parse_args()

    print(f"[AI] Nap mo hinh {args.model} ...")
    model = YOLO(args.model)
    client = make_mqtt(args.mqtt, args.port)
    cam = LatestFrame(args.rtsp)

    last_seen = 0.0
    sent_state, sent_count, sent_cam = None, None, None
    last_beat = 0.0

    while True:
        t0 = time.time()
        frame, age = cam.get()
        cam_ok = frame is not None and age < FRAME_MAX_AGE

        count = 0
        if cam_ok:
            result = model.predict(frame, imgsz=args.imgsz, conf=args.conf,
                                   classes=[PERSON_CLASS], verbose=False)[0]
            count = len(result.boxes)
            if count > 0:
                last_seen = time.time()
            if args.show:
                cv2.imshow("Phat hien nguoi (nhan q de thoat)", result.plot())
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break

        if not cam_ok:
            state = "KHONG_RO"
        elif time.time() - last_seen < args.timeout:
            state = "CO_NGUOI"
        else:
            state = "KHONG_CO_NGUOI"

        now = time.time()
        cam_text = "ONLINE" if cam_ok else "OFFLINE"
        if cam_text != sent_cam:
            client.publish(T_CAMERA, cam_text, retain=True)
            sent_cam = cam_text
        if state != sent_state or now - last_beat >= HEARTBEAT:
            client.publish(T_PRESENCE, state, retain=True)
            last_beat = now
            if state != sent_state:
                print(f"[AI] Trang thai: {state}")
            sent_state = state
        if count != sent_count:
            client.publish(T_COUNT, str(count), retain=True)
            sent_count = count

        print(f"[AI] nguoi={count}  trang_thai={state}  camera={cam_text}  "
              f"xu_ly={time.time() - t0:.2f}s", flush=True)
        time.sleep(max(0.0, args.every - (time.time() - t0)))

    client.publish(T_PRESENCE, "KHONG_RO", retain=True)
    client.loop_stop()


if __name__ == "__main__":
    main()
