# Hướng dẫn cải tiến B5: phát hiện người bằng camera để bật quạt

**Đề tài:** Giám sát nhiệt độ, độ ẩm và điều khiển quạt bằng ESP32 – Nhóm 4
**Điều kiện:** mạch quạt B4 đã chạy được theo `Huong-dan-bat-dau-du-an.md`.

---

## 0. Tổng quan

### Ý tưởng
Quạt chỉ nên chạy khi **phòng nóng và có người**. Phòng trống thì nóng mấy cũng không cần quạt, đỡ tốn điện. Camera IP quay phòng, **Raspberry Pi 4 chạy mô hình AI (YOLO)** nhận diện người ngay tại chỗ, rồi báo kết quả cho ESP32 qua MQTT.

### Kiến trúc

```
Camera IP ──(video RTSP, trong mạng LAN)──> Raspberry Pi 4
                                              ├─ presence_detector.py: YOLO nhận diện người
                                              │     └─ MQTT: iotfrontier/presence
                                              ├─ Mosquitto (broker, chuyển từ laptop sang)
                                              └─ Node-RED + dashboard
                                                     ▲
                                  MQTT qua Wi-Fi     │
ESP32 + DHT22 + relay + quạt ────────────────────────┘   (mạch giữ nguyên như B4)
```

### Luật bật quạt mới

| Nhiệt độ | Có người? | Quạt |
|---|---|---|
| ≥ 30 °C | Có | **BẬT** |
| ≥ 30 °C | Vắng (không thấy người liên tục 5 phút) | **TẮT** |
| ≤ 29 °C | Bất kỳ | **TẮT** |
| Giữa 29 và 30 °C | Có | Giữ nguyên trạng thái |
| Bất kỳ | **Không rõ** (camera/Pi hỏng, mất mạng) | Chạy theo nhiệt độ như B4 |

Dòng cuối là **chế độ dự phòng**: AI hỏng thì hệ thống không chết, chỉ quay về cách cũ.

### Linh kiện

| Thiết bị | Dùng ở B5 không |
|---|---|
| Mạch ESP32 + DHT22 + relay + quạt | ✅ Giữ nguyên, chỉ nạp firmware mới |
| Camera IP | ✅ Nguồn hình |
| Raspberry Pi 4 | ✅ Chạy AI, broker, Node-RED. **Bỏ được laptop** |
| STM32, ESP8266 | ❌ Chưa cần cho phát hiện người, để giai đoạn sau (mục 10) |

Cần có sẵn cho Pi 4: **nguồn USB-C 5V 3A**, **thẻ microSD ≥ 16 GB**, nên có **tản nhiệt/quạt cho Pi** (chạy AI làm Pi nóng), nên có **dây mạng LAN** cắm Pi vào router cho luồng video ổn định.

### File đi kèm

| File | Chạy ở đâu |
|---|---|
| `pi/presence_detector.py` | Raspberry Pi 4: nhận diện người, gửi MQTT |
| `pi/presence.service` | Raspberry Pi 4: tự chạy script khi bật Pi |
| `firmware/b5_presence/b5_presence.ino` | ESP32 (bản B4 vẫn giữ nguyên để thử lại YC01–YC05) |
| `nodered/flow_b5.json` | Node-RED trên Pi |

**Thời gian dự kiến:** khoảng 1 tuần. Bước 1–3 mất 1–2 buổi, bước 4 mất 1–2 buổi (cài thư viện AI khá lâu), bước 5–8 mất 1–2 buổi.

---

## 1. Chuẩn bị Raspberry Pi 4

### 1.1 Cài hệ điều hành (bỏ qua nếu Pi đã chạy)
1. Trên laptop, tải **Raspberry Pi Imager** và chọn **Raspberry Pi OS (64-bit)**. **Phải là bản 64-bit**, vì thư viện AI không chạy trên bản 32-bit.
2. Bấm **Edit settings** trước khi ghi thẻ:
   - Đặt tên máy, ví dụ `pi-nhom4`.
   - Tạo **username/mật khẩu** và **nhớ username** (dùng ở bước 6).
   - Nhập Wi-Fi (**cùng Wi-Fi với ESP32**), nếu không cắm dây LAN.
   - Tab Services: bật **SSH**.
3. Ghi thẻ, cắm vào Pi, cấp nguồn, đợi khoảng 2 phút.

### 1.2 Kết nối vào Pi từ laptop
```bash
ssh TEN_USER@pi-nhom4.local
```
Không vào được thì xem IP của Pi trong trang quản lý router, rồi dùng `ssh TEN_USER@IP_CUA_PI`.

### 1.3 Kiểm tra Pi (chạy trên Pi)
```bash
uname -m && free -h && hostname -I
```
- `uname -m` phải ra **aarch64** (tức 64-bit).
- `free -h`: dòng **Mem total** là dung lượng RAM. Pi **2 GB** vẫn chạy được, nhưng nên tạo thêm swap ở mục 4.
- `hostname -I`: **ghi lại IP của Pi**. ESP32 và script cần IP này.

> Nên vào trang quản lý router, mục **DHCP reservation / IP tĩnh**, để Pi luôn giữ một IP. Nếu IP Pi đổi, ESP32 sẽ không tìm thấy broker.

Cập nhật hệ thống:
```bash
sudo apt update && sudo apt full-upgrade -y
```

---

## 2. Chuyển broker và Node-RED sang Pi

### 2.1 Mosquitto
```bash
sudo apt install -y mosquitto mosquitto-clients
```
```bash
printf "listener 1883\nallow_anonymous true\n" | sudo tee /etc/mosquitto/conf.d/lan.conf
```
```bash
sudo systemctl enable --now mosquitto && sudo systemctl restart mosquitto
```

### 2.2 Node-RED
Dùng script cài đặt chính thức của Node-RED cho Raspberry Pi (nó hỏi vài câu, cứ trả lời `y`):
```bash
bash <(curl -sL https://github.com/node-red/linux-installers/releases/latest/download/update-nodejs-and-nodered-deb)
```
```bash
sudo systemctl enable --now nodered.service
```
```bash
cd ~/.node-red && npm install node-red-dashboard@3.6.6 && sudo systemctl restart nodered
```

### 2.3 Nhập flow mới
1. Trên laptop mở `http://IP_CUA_PI:1880`.
2. **Menu ≡ → Import →** chọn file `nodered/flow_b5.json` → **Import → Deploy**.
3. Bấm đúp một node **mqtt in** → kiểm tra Server là **`localhost`**, cổng 1883.

Dashboard ở `http://IP_CUA_PI:1880/ui`, so với B4 có thêm các ô: **Người trong phòng, Số người thấy, Chế độ điều khiển, Camera**.

> Muốn giữ broker trên laptop như cũ cũng được. Khi đó bỏ qua 2.1–2.3, và ở bước 4 chạy script với `--mqtt IP_LAPTOP`.

---

## 3. Lấy luồng video từ camera IP (RTSP)

### 3.1 Bật RTSP trong app camera
Mỗi hãng một cách. Đường dẫn dưới đây là dạng **thường gặp**, phải thử bằng VLC (mục 3.2) cho chắc:

| Hãng | Bật RTSP ở đâu | URL RTSP thường dùng (luồng phụ, độ phân giải thấp) |
|---|---|---|
| **TP-Link Tapo** | App Tapo → camera → Cài đặt → Cài đặt nâng cao → **Tài khoản camera** (tạo user/mật khẩu riêng) | `rtsp://USER:PASS@IP_CAM:554/stream2` |
| **Imou / Dahua** | Mật khẩu là mã an toàn dán dưới camera hoặc mật khẩu thiết bị | `rtsp://admin:PASS@IP_CAM:554/cam/realmonitor?channel=1&subtype=1` |
| **Ezviz / Hikvision** | Mật khẩu là **mã xác minh** 6 chữ dán dưới camera. Một số mẫu phải bật mục "RTSP"/"Local" trong app | `rtsp://admin:MA_XAC_MINH@IP_CAM:554/h264/ch1/sub/av_stream` |
| **Yoosee và camera Trung Quốc khác** | Thử, hoặc dùng phần mềm ONVIF Device Manager để dò | `rtsp://admin:PASS@IP_CAM:554/onvif1` |
| **Xiaomi (Mi Home)** | Đa số mẫu **không hỗ trợ RTSP** | Xem mục 3.3 |

- **IP_CAM**: xem trong app camera (thông tin thiết bị) hoặc trong trang quản lý router.
- Dùng **luồng phụ** (stream2, subtype=1, sub) cho nhẹ. Mô hình chỉ cần ảnh nhỏ.

### 3.2 Thử bằng VLC trên laptop
VLC → **Media → Open Network Stream** → dán URL → **Play**. Thấy hình là URL đúng. Không thấy thì đổi đường dẫn khác trong bảng, hoặc kiểm tra user/mật khẩu.

### 3.3 Camera không có RTSP thì sao
- Dùng **webcam USB** cắm thẳng vào Pi (~100.000–150.000 đ), chạy script với `--rtsp 0`.
- Hoặc dùng **điện thoại Android cũ** với app *IP Webcam*: app cung cấp sẵn một địa chỉ video để đưa vào `--rtsp`.

---

## 4. Cài phần nhận diện người trên Pi

### 4.1 (Pi 2 GB) Tăng swap để cài không bị treo
```bash
sudo sed -i 's/^CONF_SWAPSIZE=.*/CONF_SWAPSIZE=2048/' /etc/dphys-swapfile && sudo systemctl restart dphys-swapfile
```
Nếu Pi báo không có file `/etc/dphys-swapfile` (bản OS mới dùng cách khác) thì bỏ qua bước này.

### 4.2 Tạo môi trường Python và cài thư viện
```bash
sudo apt install -y python3-venv python3-pip libgl1
```
```bash
python3 -m venv ~/presence-env && source ~/presence-env/bin/activate
```
```bash
pip install --upgrade pip && pip install ultralytics paho-mqtt
```
Lệnh cuối tải PyTorch và OpenCV, có thể mất **15–40 phút**. Cứ để chạy.

### 4.3 Chép script lên Pi
Trên **laptop**, trong thư mục chứa file `pi/presence_detector.py`:
```bash
ssh TEN_USER@pi-nhom4.local "mkdir -p ~/presence"
```
```bash
scp pi/presence_detector.py TEN_USER@pi-nhom4.local:~/presence/
```

### 4.4 Chuyển mô hình sang dạng NCNN cho chạy nhanh hơn trên Pi
Trên **Pi**:
```bash
source ~/presence-env/bin/activate && cd ~/presence
```
```bash
yolo export model=yolov8n.pt format=ncnn imgsz=320
```
Lệnh tự tải `yolov8n.pt` (bản YOLO nhỏ nhất) rồi tạo thư mục `yolov8n_ncnn_model`. Nếu bước này lỗi, cứ dùng thẳng `--model yolov8n.pt`, chỉ chậm hơn.

### 4.5 Chạy thử
```bash
RTSP_URL='rtsp://USER:PASS@IP_CAM:554/stream2' python presence_detector.py --model yolov8n_ncnn_model --timeout 30
```
- `--timeout 30`: chỉ chờ 30 giây là coi như vắng, cho dễ thử. Khi chạy thật dùng 300 (5 phút).
- Pi có cắm màn hình thì thêm `--show` để xem khung nhận diện vẽ quanh người.

Màn hình sẽ in mỗi giây một dòng:
```
[AI] nguoi=1  trang_thai=CO_NGUOI  camera=ONLINE  xu_ly=0.35s
```
Đứng trước camera rồi đi ra, xem `nguoi` và `trang_thai` đổi theo.

Mở thêm một terminal SSH khác vào Pi để xem tin MQTT:
```bash
mosquitto_sub -h localhost -t 'iotfrontier/#' -v
```

---

## 5. Nạp firmware B5 cho ESP32

1. Mở `firmware/b5_presence/b5_presence.ino` bằng Arduino IDE.
2. **Chép phần CẤU HÌNH từ bản B4 đang chạy đúng** sang: `WIFI_SSID`, `WIFI_PASS`, `RELAY_ACTIVE_LOW`.
3. Sửa **`MQTT_HOST` thành IP của Pi** (bước 1.3). Nếu giữ broker trên laptop thì để IP laptop.
4. Nạp. Serial Monitor (115200) sẽ in thêm cột `nguoi=`:
   ```
   [AI] Nguoi trong phong: CO (CO_NGUOI)
   T=31.20 C  H=65.00 %RH  nguoi=CO  quat=BAT  mqtt=ok
   ```

**Thử logic trước, chưa cần camera:** đặt `#define TEST_MODE 1` (nhiệt độ giả đổi giữa 28 và 31 °C, mỗi mức khoảng 12 giây) rồi tự gửi trạng thái người từ Pi:
```bash
mosquitto_pub -h localhost -t iotfrontier/presence -m CO_NGUOI -r
```
```bash
mosquitto_pub -h localhost -t iotfrontier/presence -m KHONG_CO_NGUOI -r
```
Thử xong thì đặt lại `TEST_MODE 0` và nạp lại.

---

## 6. Cho script tự chạy khi bật Pi

1. Tạo file chứa URL camera (có mật khẩu, nên để riêng):
   ```bash
   echo "RTSP_URL=rtsp://USER:PASS@IP_CAM:554/stream2" > ~/presence/.env && chmod 600 ~/presence/.env
   ```
2. Chép `pi/presence.service` lên Pi (bằng `scp` như bước 4.3, vào thư mục `~/presence`). File mẫu dùng username `pi`; lệnh sau tự thay bằng username của bạn rồi cài vào hệ thống:
   ```bash
   cd ~/presence && sed -i "s#/home/pi#$HOME#g; s#^User=pi#User=$(whoami)#" presence.service && sudo cp presence.service /etc/systemd/system/
   ```
3. Bật dịch vụ:
   ```bash
   sudo systemctl daemon-reload && sudo systemctl enable --now presence
   ```
4. Xem log:
   ```bash
   journalctl -u presence -f
   ```

Từ giờ chỉ cần cắm điện Pi, camera và mạch ESP32 là cả hệ thống tự chạy, **không cần laptop**.

---

## 7. Đặt camera
- Đặt chỗ **nhìn thấy cả phòng**, ví dụ góc trên, chéo xuống.
- **Tránh quay thẳng vào cửa sổ** (ngược sáng thì nhận diện kém).
- Ban đêm nên dùng camera có **hồng ngoại**. Mô hình vẫn nhận ra người trên ảnh đen trắng, nhưng kém hơn ban ngày.

---

## 8. Kiểm thử và tiêu chí nghiệm thu mới (thêm vào báo cáo)

| Mã | Yêu cầu | Cách thử | Đạt khi |
|---|---|---|---|
| **YC06** | Phát hiện có người | Lần lượt: đứng, đi lại, **ngồi yên**, rồi ra khỏi khung hình. Lặp 10 lần | `CO_NGUOI` trong ≤ 3 s khi vào khung. `KHONG_CO_NGUOI` sau đúng thời gian chờ khi rời đi. Đúng ≥ 9/10 lần |
| **YC07** | Quạt theo nhiệt độ **và** người | `TEST_MODE 1` + `mosquitto_pub` như bước 5 | 31 °C + có người → BẬT. 31 °C + vắng → TẮT. 28 °C + có người → TẮT |
| **YC08** | Dự phòng khi AI hỏng | Đang chạy thì tắt script (`sudo systemctl stop presence`) hoặc rút điện camera | Trong ≤ 60 s, dashboard báo **CHI_NHIET_DO**, quạt chạy theo nhiệt độ như B4 |
| **YC09** | Tốc độ xử lý | Đọc cột `xu_ly=` trong log | Mỗi lần nhận diện ≤ 1 s |

Chụp ảnh hoặc quay video từng bài thử. Ghi lại cột `xu_ly` và `vcgencmd measure_temp` (nhiệt độ Pi) để đưa vào báo cáo.

---

## 9. Lỗi thường gặp

| Hiện tượng | Cách sửa |
|---|---|
| `[CAM] Khong mo duoc camera` lặp lại | Sai URL/mật khẩu RTSP, thử lại bằng VLC. Pi và camera phải **cùng mạng** |
| `pip install ultralytics` lỗi hoặc treo | Kiểm tra `uname -m` ra aarch64. Tăng swap (4.1). Chạy lại lệnh |
| `ImportError: libGL.so.1` | `sudo apt install -y libgl1` |
| `xu_ly` > 2 s | Dùng mô hình NCNN (4.4), giảm `--imgsz 256`, gắn tản nhiệt cho Pi, kiểm tra `vcgencmd measure_temp` (> 80 °C là Pi tự giảm tốc) |
| Nhận nhầm áo treo, ảnh người trên tường là người | Tăng `--conf 0.6`, đổi góc camera |
| ESP32 báo `nguoi=?` mãi | ESP32 chưa nhận tin. Kiểm tra `MQTT_HOST` là IP Pi, chạy `mosquitto_sub` xem Pi có gửi `iotfrontier/presence` không |
| Dashboard không có ô mới | Chưa import `flow_b5.json` hoặc chưa bấm **Deploy** |

---

## 10. Giai đoạn sau: tận dụng STM32 và ESP8266 (tùy chọn)
- **STM32:** làm khối điều khiển quạt thời gian thực, **điều tốc bằng PWM** (cần module MOSFET thay relay). Nhận lệnh từ ESP32 qua **UART** với khung tự thiết kế (byte đầu, dữ liệu, checksum). Hợp môn Thiết kế giao tiếp nhúng.
- **ESP8266:** nút cảm biến thứ hai ở phòng khác, gửi về cùng broker trên Pi.

Làm sau khi YC06–YC09 đã đạt.

---

## 11. Lưu ý khi thuyết trình
- Gọi đúng tên: **Edge AI**. Nhận diện chạy ngay trên Pi 4 trong mạng nội bộ, **ảnh không lưu, không gửi lên cloud**. Đây là điểm cộng về quyền riêng tư.
- Pi 4 là **máy tính nhúng chạy Linux**, ESP32 là **vi điều khiển**. Hai tầng này phối hợp qua MQTT: tầng trên lo việc nặng (AI), tầng dưới lo điều khiển thời gian thực.
- Nhấn mạnh **chế độ dự phòng** (YC08): AI hỏng thì hệ thống vẫn chạy theo nhiệt độ. Đây là tư duy thiết kế hệ nhúng an toàn.
- Mô hình dùng là **YOLOv8n đã huấn luyện sẵn trên bộ dữ liệu COCO**, nhóm không tự huấn luyện. Nói rõ điều này nếu thầy hỏi.
