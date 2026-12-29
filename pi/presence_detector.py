import os
import time
import threading
import cv2
import paho.mqtt.client as mqtt
from ultralytics import YOLO

# ================= CAU HINH =================
os.environ["OPENCV_FFMPEG_CAPTURE_OPTIONS"] = "rtsp_transport;tcp"


def load_env(path):
    """Doc file .env dang TEN=GIA_TRI. Bien moi truong co san duoc uu tien."""
    if not os.path.exists(path):
        return

    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()

            if not line or line.startswith("#") or "=" not in line:
                continue

            key, value = line.split("=", 1)
            os.environ.setdefault(
                key.strip(),
                value.strip().strip("'\"")
            )


# File .env nam cung thu muc voi script, khong dua len GitHub
load_env(os.path.join(
    os.path.dirname(os.path.abspath(__file__)),
    ".env"
))

RTSP_URL = os.environ.get("RTSP_URL", "")
MODEL_PATH = os.path.expanduser(
    os.environ.get("MODEL_PATH", "~/yolo11n_ncnn_model")
)

MQTT_BROKER = os.environ.get("MQTT_BROKER", "127.0.0.1")
MQTT_PORT = 1883
MQTT_TOPIC = "phong/quat/heartbeat"

CONF_THRESHOLD = 0.55
DETECT_INTERVAL = 0.5

ON_DELAY = 1.0
OFF_DELAY = 3.0

HEARTBEAT_INTERVAL = 1.0
FRAME_TIMEOUT = 3.0

# SHOW_VIDEO=0 khi chay nen (systemd), vi khong co man hinh
SHOW_VIDEO = os.environ.get("SHOW_VIDEO", "1") != "0"


# ================= CAMERA RTSP =================
class RTSPCamera:
    def __init__(self, url):
        self.url = url
        self.running = True
        self.lock = threading.Lock()

        self.frame = None
        self.frame_time = 0.0
        self.frame_id = 0

        self.thread = threading.Thread(
            target=self._update,
            daemon=True
        )
        self.thread.start()

    def _update(self):
        cap = None

        try:
            while self.running:

                if cap is None:
                    cap = cv2.VideoCapture(
                        self.url,
                        cv2.CAP_FFMPEG
                    )

                ret, frame = cap.read()

                if ret:
                    with self.lock:
                        self.frame = frame
                        self.frame_time = time.monotonic()
                        self.frame_id += 1

                else:
                    cap.release()
                    cap = None
                    time.sleep(0.5)

        finally:
            if cap is not None:
                cap.release()

    def read(self):
        with self.lock:
            return (
                self.frame,
                self.frame_time,
                self.frame_id
            )

    def stop(self):
        self.running = False
        self.thread.join(timeout=1)


# ================= LOC TRANG THAI =================
class PresenceFilter:

    def __init__(self):
        self.reset()

    def reset(self):
        self.on = False
        self.seen_since = None
        self.absent_since = None

    def update(self, person_count, now):

        previous = self.on

        if person_count > 0:

            self.absent_since = None

            if self.seen_since is None:
                self.seen_since = now

            elif now - self.seen_since >= ON_DELAY:
                self.on = True

        else:

            self.seen_since = None

            if self.absent_since is None:
                self.absent_since = now

            elif now - self.absent_since >= OFF_DELAY:
                self.on = False

        return self.on != previous


# ================= MQTT =================
def connect_mqtt():

    client = mqtt.Client(
        mqtt.CallbackAPIVersion.VERSION2
    )

    # Last Will: Broker gui OFF khi Pi mat ket noi
    client.will_set(
        MQTT_TOPIC,
        "OFF",
        qos=1,
        retain=False
    )

    client.connect(
        MQTT_BROKER,
        MQTT_PORT,
        keepalive=10
    )

    client.loop_start()

    return client


def send_state(client, present, wait=False):

    if not client.is_connected():
        return False

    message = "ON" if present else "OFF"

    info = client.publish(
        MQTT_TOPIC,
        message,
        qos=0,
        retain=False
    )

    if info.rc != mqtt.MQTT_ERR_SUCCESS:
        return False

    if wait:
        try:
            info.wait_for_publish(timeout=2)
        except (RuntimeError, ValueError):
            return False

    return True


# ================= MAIN =================
def main():

    if not RTSP_URL:
        raise SystemExit(
            "[LOI] Chua co RTSP_URL. "
            "Chep .env.example thanh .env roi dien dia chi camera."
        )

    print("[MQTT] Dang ket noi...")
    mqtt_client = connect_mqtt()

    cam = None
    state = PresenceFilter()

    last_detect_time = 0.0
    last_publish_time = -float("inf")
    last_frame_id = -1
    last_result_time = None

    person_count = 0
    boxes = []
    camera_lost = False

    try:

        print("[YOLO] Dang tai mo hinh...")
        model = YOLO(MODEL_PATH, task="detect")

        print("[CAMERA] Dang ket noi...")
        cam = RTSPCamera(RTSP_URL)

        print("[SYSTEM] He thong dang chay")
        print("Nhan q hoac Ctrl+C de dung")

        while True:

            now = time.monotonic()

            frame, frame_time, frame_id = cam.read()

            # Kiem tra camera mat tin hieu
            if (
                frame is None
                or now - frame_time >= FRAME_TIMEOUT
            ):

                if not camera_lost:

                    print(
                        "[FAIL-SAFE] Mat camera -> OFF"
                    )

                    state.reset()
                    boxes = []
                    person_count = 0

                    send_state(mqtt_client, False)

                    camera_lost = True
                    last_result_time = None

                # Khong gui heartbeat neu mat camera
                if SHOW_VIDEO:
                    if cv2.waitKey(1) & 0xFF == ord("q"):
                        break

                time.sleep(0.05)
                continue

            # Camera ket noi tro lai
            if camera_lost:

                print("[CAMERA] Da ket noi lai")

                camera_lost = False
                state.reset()

                last_publish_time = -float("inf")

            # Chi nhan dien tren khung hinh moi
            if (
                frame_id != last_frame_id
                and now - last_detect_time >= DETECT_INTERVAL
            ):

                last_detect_time = now
                last_frame_id = frame_id

                results = model.predict(
                    frame,
                    classes=[0],
                    conf=CONF_THRESHOLD,
                    imgsz=320,
                    verbose=False
                )

                completed = time.monotonic()

                # Khong su dung ket qua AI da qua cu
                if completed - frame_time >= FRAME_TIMEOUT:

                    state.reset()
                    last_result_time = None

                    send_state(mqtt_client, False)

                    last_publish_time = -float("inf")
                    continue

                # Khoang trong qua lau se reset xac nhan
                if (
                    last_result_time is not None
                    and completed - last_result_time >= FRAME_TIMEOUT
                ):
                    state.reset()

                last_result_time = completed

                boxes = results[0].boxes
                person_count = len(boxes)

                changed = state.update(
                    person_count,
                    completed
                )

                # Gui ngay khi thay doi trang thai
                # Hoac gui heartbeat dinh ky moi 1 giay
                if (
                    changed
                    or completed - last_publish_time
                    >= HEARTBEAT_INTERVAL
                ):

                    if send_state(mqtt_client, state.on):

                        last_publish_time = completed

                        print(
                            f"[HEARTBEAT] "
                            f"Nguoi: {person_count} | "
                            f"Presence: "
                            f"{'ON' if state.on else 'OFF'}"
                        )

            # ================= HIEN THI =================
            if SHOW_VIDEO:

                display = frame.copy()

                for b in boxes:

                    x1, y1, x2, y2 = map(
                        int,
                        b.xyxy[0]
                    )

                    conf = float(b.conf[0])

                    cv2.rectangle(
                        display,
                        (x1, y1),
                        (x2, y2),
                        (0, 255, 0),
                        2
                    )

                    cv2.putText(
                        display,
                        f"Person {conf:.2f}",
                        (x1, max(20, y1 - 8)),
                        cv2.FONT_HERSHEY_SIMPLEX,
                        0.6,
                        (0, 255, 0),
                        2
                    )

                status_text = (
                    f"Nguoi: {person_count} | "
                    f"Presence: {'ON' if state.on else 'OFF'}"
                )

                color = (
                    (0, 255, 0)
                    if state.on
                    else (0, 0, 255)
                )

                cv2.putText(
                    display,
                    status_text,
                    (10, 30),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.8,
                    color,
                    2
                )

                cv2.imshow(
                    "Camera IP - Nhan dien nguoi",
                    display
                )

                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break

            else:
                time.sleep(0.05)

    except KeyboardInterrupt:

        print("\n[SYSTEM] Dang dung chuong trinh...")

    finally:

        # Gui OFF truoc khi dung MQTT
        try:

            if send_state(
                mqtt_client,
                False,
                wait=True
            ):
                print("[SHUTDOWN] Da gui OFF")

            else:
                print("[SHUTDOWN] ESP32 se xu ly timeout")

        finally:

            mqtt_client.disconnect()
            mqtt_client.loop_stop()

            if cam is not None:
                cam.stop()

            if SHOW_VIDEO:
                cv2.destroyAllWindows()

            print("[SYSTEM] Da dung chuong trinh")


if __name__ == "__main__":
    main()
