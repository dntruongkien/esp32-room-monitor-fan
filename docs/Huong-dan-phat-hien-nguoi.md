# Hướng dẫn cải tiến B5: phát hiện người bằng camera để bật quạt

**Đề tài:** Giám sát nhiệt độ, độ ẩm và điều khiển quạt bằng ESP32 – Nhóm 4
**Điều kiện:** đã cài Arduino IDE và nạp được code cho ESP32 theo `Huong-dan-bat-dau-du-an.md`.

---

## 0. Tổng quan

### Ý tưởng
Quạt chỉ nên chạy khi **phòng nóng và có người**. Phòng trống thì nóng mấy cũng không cần quạt, đỡ tốn điện. Camera IP quay phòng, **Raspberry Pi 4 chạy mô hình AI (YOLO)** nhận diện người ngay tại chỗ, rồi báo kết quả cho ESP32 qua MQTT.

### Kiến trúc

```
Camera IP ──(video RTSP, trong mạng LAN)──> Raspberry Pi 4
                                              ├─ presence_detector.py: YOLO11n nhận diện người
                                              │     └─ MQTT: phong/quat/heartbeat (ON/OFF mỗi 1 s)
                                              ├─ Mosquitto (broker, chuyển từ laptop sang)
                                              └─ Node-RED + dashboard
                                                     ▲
                    MQTT qua Wi-Fi: home/room/telemetry (JSON mỗi 3 s)
                                                     │
ESP32 + DHT22 + OLED + relay + quạt ─────────────────┘
```

Pi chỉ báo phòng có người hay không. **ESP32 quyết định bật hay tắt quạt.** Node-RED chỉ hiển thị.

### Luật bật quạt

| Tình huống | Có người? | Nhiệt độ | Quạt |
|---|---|---|---|
| Mất Wi-Fi/MQTT, quá 5 s không có tin từ Pi, hoặc DHT22 lỗi | **Không rõ** | Bất kỳ | **TẮT** |
| Phòng trống | Vắng (không thấy người liên tục 3 s) | Bất kỳ | **TẮT** |
| Phòng nóng | Có (thấy người liên tục 1 s) | ≥ 18 °C | **BẬT** |
| Ở giữa | Có | Trên 16 và dưới 18 °C | Giữ nguyên trạng thái |
| Phòng đã mát | Có | ≤ 16 °C | **TẮT** |

Dòng đầu là lựa chọn an toàn: không biết phòng có ai thì không cho quạt chạy thừa. Đổi lại, Pi hỏng thì người trong phòng mất quạt cho tới khi sửa xong.

### Linh kiện

| Thiết bị | Dùng ở B5 không |
|---|---|
| Mạch ESP32 + DHT22 + relay + quạt | ✅ Dùng lại, nhưng **đổi chân** theo `So-Do-Phan-Cung.md` |
| Màn hình OLED SSD1306 128×64, I2C | ✅ Hiện số đo, trạng thái và lỗi tại chỗ |
| Camera IP | ✅ Nguồn hình |
| Raspberry Pi 4 | ✅ Chạy AI, broker, Node-RED. **Bỏ được laptop** |
| STM32, ESP8266 | ❌ Chưa cần cho phát hiện người, để giai đoạn sau (mục 10) |

Cần có sẵn cho Pi 4: **nguồn USB-C 5V 3A**, **thẻ microSD ≥ 16 GB**, nên có **tản nhiệt/quạt cho Pi** (chạy AI làm Pi nóng), nên có **dây mạng LAN** cắm Pi vào router cho luồng video ổn định.

### File đi kèm

| File | Chạy ở đâu |
|---|---|
| `pi/presence_detector.py` | Raspberry Pi 4: nhận diện người, gửi MQTT |
| `pi/.env.example` | Raspberry Pi 4: file mẫu để điền địa chỉ camera |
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
- `hostname -I`: **ghi lại IP của Pi**. ESP32 cần IP này.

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

Dashboard ở `http://IP_CUA_PI:1880/ui`, tab **Nhom 4 - B5**: nhiệt độ, độ ẩm, biểu đồ 10 phút, **Quat**, **Nguoi trong phong**, **Tin hieu tu Pi**.

> Muốn giữ broker trên laptop như cũ cũng được. Khi đó bỏ qua 2.1–2.3, và ở bước 4 điền `MQTT_BROKER=IP_LAPTOP` trong file `.env`.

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
Dùng **điện thoại Android cũ** với app *IP Webcam*: app cung cấp sẵn một địa chỉ video để điền vào `RTSP_URL`. Script hiện chưa hỗ trợ webcam USB.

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
Trên **laptop**, trong thư mục gốc của repo:
```bash
ssh TEN_USER@pi-nhom4.local "mkdir -p ~/presence"
```
```bash
scp pi/presence_detector.py pi/.env.example pi/presence.service TEN_USER@pi-nhom4.local:~/presence/
```

### 4.4 Tạo mô hình NCNN
Script tìm mô hình ở `~/yolo11n_ncnn_model`. File mô hình nặng nên không nằm trong repo. Có hai cách:

**Cách 1: mô hình gốc của Ultralytics.** Chạy trên Pi:
```bash
source ~/presence-env/bin/activate && cd ~
```
```bash
yolo export model=yolo11n.pt format=ncnn imgsz=320
```
Lệnh tự tải `yolo11n.pt` rồi tạo thư mục `~/yolo11n_ncnn_model`.

**Cách 2: mô hình nhóm đã tinh chỉnh** (mục 6.6 của báo cáo). Xuất `best.pt` trên máy huấn luyện, đổi tên thư mục kết quả thành `yolo11n_ncnn_model` rồi chép sang Pi bằng `scp -r`. Nếu trên Pi đã có mô hình gốc thì đổi tên thư mục cũ trước để giữ lại.

### 4.5 Điền file `.env`
```bash
cd ~/presence && cp .env.example .env && chmod 600 .env && nano .env
```

| Dòng | Điền gì |
|---|---|
| `RTSP_URL` | Địa chỉ camera đã thử ở mục 3.2 |
| `MODEL_PATH` | Để nguyên nếu mô hình ở `~/yolo11n_ncnn_model` |
| `MQTT_BROKER` | Để nguyên `127.0.0.1` nếu broker chạy trên Pi |
| `SHOW_VIDEO` | `1`: hiện cửa sổ video, cần màn hình. `0`: chạy qua SSH hoặc chạy nền |

File `.env` chứa mật khẩu camera, **không đưa lên GitHub** (đã có trong `.gitignore`).

### 4.6 Chạy thử
```bash
source ~/presence-env/bin/activate && cd ~/presence
```
```bash
SHOW_VIDEO=0 python presence_detector.py
```
Màn hình sẽ in khoảng mỗi giây một dòng:
```
[HEARTBEAT] Nguoi: 1 | Presence: ON
```
Đứng trước camera rồi đi ra, xem `Nguoi` và `Presence` đổi theo.

Mở thêm một terminal SSH khác vào Pi để xem tin MQTT:
```bash
mosquitto_sub -h localhost -t phong/quat/heartbeat -t home/room/telemetry -v
```

Các mốc thời gian và ngưỡng là hằng số ở đầu `presence_detector.py`: `CONF_THRESHOLD` 0,55, `ON_DELAY` 1 s, `OFF_DELAY` 3 s, `HEARTBEAT_INTERVAL` 1 s, `FRAME_TIMEOUT` 3 s.

---

## 5. Nối dây và nạp firmware B5 cho ESP32

1. Nối dây theo `So-Do-Phan-Cung.md`. **Chân khác bản B4.**
2. Trong Arduino IDE, cài thêm hai thư viện `Adafruit SSD1306` và `Adafruit GFX Library`. `PubSubClient` và `DHT sensor library for ESPx` đã có từ B4.
3. Mở `firmware/b5_presence/b5_presence.ino`. Kiểm tra phần **CONFIG**: `WIFI_SSID`, `WIFI_PASS`, và `MQTT_HOST` là **IP của Pi** (bước 1.3).
4. Nạp. Serial Monitor (115200) in mỗi 3 giây:
   ```
   RAW: 21.30 C | 45.50 %
   T=21.30 C | H=45.50 % | AI=OK | Nguoi=CO | Quat=BAT
   ```

> Trong thư mục `b5_presence` chỉ để **một** file `.ino`. Arduino IDE ghép mọi file `.ino` cùng thư mục thành một chương trình, nên để hai bản sẽ báo lỗi khai báo trùng.

**Thử luật quạt khi chưa có camera:** tắt script trên Pi, rồi gửi tay trạng thái mỗi giây. ESP32 chỉ tin trạng thái trong 5 giây, nên gửi một lần thì quạt sẽ tự tắt.
```bash
while true; do mosquitto_pub -h localhost -t phong/quat/heartbeat -m ON; sleep 1; done
```
Nhấn Ctrl+C để dừng: sau 5 giây quạt phải tắt và OLED hiện `AI: MAT TIN HIEU`. Đổi `ON` thành `OFF` để thử phòng trống. Trong `flow_b5.json` cũng có hai nút gửi `ON` và `OFF`, mỗi lần bấm có hiệu lực 5 giây.

---

## 6. Cho script tự chạy khi bật Pi

Làm bước này sau khi mục 4.6 đã chạy được, tức là đã có file `~/presence/.env`.

1. File mẫu dùng username `pi`. Lệnh sau tự thay bằng username của bạn rồi cài vào hệ thống:
   ```bash
   cd ~/presence && sed -i "s#/home/pi#$HOME#g; s#^User=pi#User=$(whoami)#" presence.service && sudo cp presence.service /etc/systemd/system/
   ```
2. Bật dịch vụ:
   ```bash
   sudo systemctl daemon-reload && sudo systemctl enable --now presence
   ```
3. Xem log:
   ```bash
   journalctl -u presence -f
   ```

Dịch vụ luôn chạy với `SHOW_VIDEO=0`. Muốn xem cửa sổ video khi demo thì dừng dịch vụ (`sudo systemctl stop presence`) rồi chạy script bằng tay, để không có hai bản cùng gửi tin.

Từ giờ chỉ cần cắm điện Pi, camera và mạch ESP32 là cả hệ thống tự chạy, **không cần laptop**.

---

## 7. Đặt camera
- Đặt chỗ **nhìn thấy cả phòng**, ví dụ góc trên, chéo xuống.
- **Tránh quay thẳng vào cửa sổ** (ngược sáng thì nhận diện kém).
- Ban đêm nên dùng camera có **hồng ngoại**. Mô hình vẫn nhận ra người trên ảnh đen trắng, nhưng kém hơn ban ngày.

---

## 8. Kiểm thử và tiêu chí nghiệm thu

Mã YC lấy theo Bảng 6.5 của báo cáo. Cột cuối là mã tương ứng trên slide.

| Mã | Yêu cầu | Cách thử | Đạt khi | Slide |
|---|---|---|---|---|
| **YC06** | Phát hiện người | Đứng, **ngồi yên**, đi lại, phòng trống, thiếu sáng hoặc bị che. Mỗi trường hợp 10 lần | Recall ≥ 90 %, lệnh ON/OFF đúng sau bộ lọc | FR02, NFR02 |
| **YC07** | Quạt theo nhiệt độ **và** người | Gửi tay ON/OFF như bước 5, làm ấm rồi để nguội DHT22 qua 18 và 16 °C | Đúng bảng luật ở mục 0 | FR03 |
| **YC08** | Tự tắt khi có sự cố | Lần lượt dừng script, ngắt camera, dừng broker | Quạt tắt khi mất kết nối hoặc quá 5 s không có tin từ Pi | FR04, NFR04 |
| **YC09** | Chạy ổn định | Chạy cả hệ thống liên tục, đọc log ESP32 và Pi | Không treo, không reset, số đo vẫn cập nhật | NFR05 |

Chụp ảnh hoặc quay video từng bài thử, lưu log Serial và log của Pi để làm minh chứng.

---

## 9. Lỗi thường gặp

| Hiện tượng | Cách sửa |
|---|---|
| `[LOI] Chua co RTSP_URL` | Chưa có file `.env` cạnh script, hoặc dòng `RTSP_URL` để trống (mục 4.5) |
| `[FAIL-SAFE] Mat camera -> OFF` và không nối lại | Sai địa chỉ hoặc mật khẩu RTSP, thử lại bằng VLC. Pi và camera phải **cùng mạng** |
| `qt.qpa.xcb: could not connect to display` | Đang chạy qua SSH mà không có màn hình. Đặt `SHOW_VIDEO=0` |
| `pip install ultralytics` lỗi hoặc treo | Kiểm tra `uname -m` ra aarch64. Tăng swap (4.1). Chạy lại lệnh |
| `ImportError: libGL.so.1` | `sudo apt install -y libgl1` |
| Nhận diện chậm | Kiểm tra đang dùng mô hình NCNN (4.4), gắn tản nhiệt cho Pi, xem `vcgencmd measure_temp` (> 80 °C là Pi tự giảm tốc) |
| Nhận nhầm áo treo, ảnh người trên tường là người | Tăng `CONF_THRESHOLD`, đổi góc camera |
| OLED báo `AI: MAT TIN HIEU` mãi | Chạy `mosquitto_sub -h localhost -t phong/quat/heartbeat -v` xem Pi có gửi tin không |
| OLED báo `MQTT:ERR` | Kiểm tra `MQTT_HOST` là IP của Pi, ESP32 và Pi cùng mạng, Mosquitto đã mở cho LAN (2.1) |
| OLED báo `DHT ERROR!` | Xem Serial để biết loại lỗi. `TIMEOUT`: kiểm tra dây GPIO23. `SPIKE`: số đo nhảy quá 3 °C hoặc 15 %RH, mẫu sau xác nhận lại thì tự hết |
| Biên dịch báo `redefinition` | Trong thư mục `b5_presence` đang có hai file `.ino`, chỉ giữ một |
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
- Nhấn mạnh **tự tắt khi có sự cố** (YC08): mất tin từ Pi quá 5 giây thì ESP32 tự tắt quạt. Chạy tiếp chỉ theo nhiệt độ khi mất AI là hướng phát triển.
- Mô hình là **YOLO11n huấn luyện sẵn trên COCO**, sau đó nhóm **tinh chỉnh trên 291 ảnh** chụp từ camera trong phòng. Kết quả 49/50 lần đúng trong báo cáo là của mô hình gốc, trước khi tinh chỉnh.
