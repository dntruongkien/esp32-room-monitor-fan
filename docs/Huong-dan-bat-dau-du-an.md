# Hướng dẫn bắt đầu dự án từ đầu
**Đề tài:** Giám sát nhiệt độ, độ ẩm qua MQTT và điều khiển quạt tự động bằng ESP32 – Nhóm 4

Hướng dẫn đi theo đúng kế hoạch trên slide: **WP2 Chuẩn bị → WP3 (B3 Baseline) → WP4 (B4 Điều khiển) → WP5 Kiểm thử**. Máy tính giả định là **Ubuntu 24.04** (máy của Kiệt). Bạn nào dùng Windows thì làm tương tự, chỉ khác bước cài Mosquitto và Node-RED.

> Hướng dẫn này dành cho **B3 và B4**. Bản cuối (B5, có camera và OLED) dùng chân khác: xem [So-Do-Phan-Cung.md](So-Do-Phan-Cung.md) và [Huong-dan-phat-hien-nguoi.md](Huong-dan-phat-hien-nguoi.md).

Đi kèm hướng dẫn này có 2 file:
- `firmware/b4_fan_control/b4_fan_control.ino`: firmware hoàn chỉnh cho B4.
- `nodered/flow_b4.json`: flow Node-RED cho dashboard B4 (nhiệt, ẩm, biểu đồ, trạng thái quạt, trạng thái cảm biến).

---

## Bước 0 – Mua linh kiện (Tiến Anh, tuần 2)

Shop Banlinhkien, chi nhánh **84 Đại Cồ Việt**, ĐT 0986746804. Giá và tồn kho xem trên web ngày 04/12/2026, chưa gồm VAT. Nên gọi giữ hàng trước vì vài món còn 1–2 cái.

**Bắt buộc – 463.000 đ**

| Món | SL | Giá | Tồn ở 84 Đại Cồ Việt |
|---|---|---|---|
| [Kit ESP32-WROOM-32, cổng Micro USB, 30 chân](https://banlinhkien.com/kit-wifi-esp32wroom32-micro-p6649289.html) | 1 | 185.000 đ | 2 |
| [Dây USB A–Micro 30 cm, có truyền dữ liệu](https://banlinhkien.com/day-usb-amicro-30cm-acmm30-p6651853.html) | 1 | 20.000 đ | 9 |
| [Cảm biến DHT22 loại 4 chân](https://banlinhkien.com/cam-bien-nhiet-do-do-am-dht22-p6650646.html) | 1 | 120.000 đ | 4 |
| [Điện trở 10 kΩ 1/4 W (50 con)](https://banlinhkien.com/tro-vach-14w-5-10k-50c-p6650263.html) | 1 | 6.000 đ | 65 |
| [Module relay 1 kênh 5 V, có jumper High/Low](https://banlinhkien.com/module-relay-mini-1-kenh-5v10a-blk-p17935540.html) | 1 | 29.000 đ | 2 |
| [Quạt 5 V 4×4 cm, 0,25 A](https://banlinhkien.com/quat-tan-nhiet-5v-4x4x1cm-40105v-p6648110.html) | 1 | 25.000 đ | 1 |
| [Adapter 5 V 1 A cho quạt](https://banlinhkien.com/nguon-adapter-5v1a-dc5.5x2.1mm-phich-tron-p8232366.html) | 1 | 30.000 đ | 17 |
| [Dây DC cái 5.5×2.1 (nối adapter ra dây trần)](https://banlinhkien.com/day-dc-cai-5.5x2.1mm-p6649898.html) | 1 | 8.000 đ | 6 |
| [Đầu nối dây SPL-2 (nối 2 dây đen)](https://banlinhkien.com/jack-noi-day-2-chan-0.084.0mm-spl2-p12118496.html) | 1 | 5.000 đ | 50 |
| [Board test 400 lỗ](https://banlinhkien.com/board-test-zy40-400-lo-8.5x5.5cm-p6649619.html) | 1 | 15.000 đ | 2 |
| [Dây cắm đực–cái 20 cm (40 sợi)](https://banlinhkien.com/day-40p-20cm-dc-hai-dau-duc-cai-tep-40-soi-p6653742.html) | 1 | 20.000 đ | 2 |

**Dự phòng, nên mua luôn – 36.000 đ** (dùng khi relay không nhận mức 3,3 V, xem bước 4.1)

| Món | SL | Giá | Tồn ở 84 Đại Cồ Việt |
|---|---|---|---|
| [Transistor 2N2222 (5 con)](https://banlinhkien.com/2n2222-to92-trans-npn-0.6a-40v-dip-5c-p6646476.html) | 1 | 2.000 đ | 16 |
| [Điện trở 1 kΩ 1/4 W (50 con)](https://banlinhkien.com/tro-vach-14w-5-1k-50c-p6653369.html) | 1 | 6.000 đ | 52 |
| [Dây cắm board test 65 sợi (đực–đực)](https://banlinhkien.com/bo-day-cam-mach-65-soi-yc65-p12118881.html) | 1 | 28.000 đ | 11 |

Đồ cần có sẵn: laptop có cổng USB-A, điện thoại phát hotspot 2,4 GHz, máy sấy tóc, kéo hoặc kìm tuốt dây, băng dính điện.

---

## Bước 1 – Cài môi trường (Kiên + Kiệt, tuần 2)

### 1.1 Arduino IDE + ESP32

1. Tải **Arduino IDE 2.x** (bản AppImage hoặc .zip cho Linux) từ trang arduino.cc.
2. Mở **File → Preferences**, ô *Additional boards manager URLs* dán:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Vào **Tools → Board → Boards Manager**, tìm `esp32`, cài gói **esp32 by Espressif Systems**.
4. Vào **Sketch → Include Library → Manage Libraries**, cài 2 thư viện:
   - `PubSubClient` của **Nick O'Leary**
   - `DHT sensor library for ESPx` của **beegee_tokyo** (đây là thư viện `DHTesp` repo gốc dùng)
5. Trên Linux phải cấp quyền đọc cổng USB, nếu không sẽ lỗi `Permission denied /dev/ttyUSB0`:
   ```bash
   sudo usermod -a -G dialout $USER
   ```
   Sau đó **đăng xuất rồi đăng nhập lại**.
6. Cắm ESP32, chọn **Tools → Board → ESP32 Dev Module**, **Tools → Port → /dev/ttyUSB0** (hoặc `/dev/ttyACM0`).

> **Ghi lại phiên bản** gói esp32, PubSubClient, DHTesp vào README của nhóm (yêu cầu ở slide 14).

### 1.2 Broker Mosquitto

```bash
sudo apt update
```
```bash
sudo apt install -y mosquitto mosquitto-clients
```

Mosquitto bản 2 mặc định **chỉ nghe trên máy laptop**, ESP32 sẽ không kết nối được. Phải mở cho mạng LAN:

```bash
printf "listener 1883\nallow_anonymous true\n" | sudo tee /etc/mosquitto/conf.d/lan.conf
```
```bash
sudo systemctl restart mosquitto
```

Kiểm tra broker chạy chưa. Mở 2 terminal:

```bash
mosquitto_sub -h localhost -t 'iotfrontier/#' -v
```
```bash
mosquitto_pub -h localhost -t iotfrontier/test -m "hello"
```

Terminal thứ nhất hiện `iotfrontier/test hello` là được.

Lấy **IP laptop** để điền vào firmware:
```bash
hostname -I
```
Nếu máy bật tường lửa (`sudo ufw status` báo active) thì mở cổng:
```bash
sudo ufw allow 1883/tcp
```

> `allow_anonymous true` chỉ dùng trong lab cho nhanh. Nếu muốn giống bài báo (có user/pass) thì làm thêm ở phần mở rộng.

### 1.3 Node-RED + dashboard 3.6.6

```bash
sudo apt install -y nodejs npm
```
```bash
sudo npm install -g --unsafe-perm node-red
```
Chạy Node-RED một lần để nó tạo thư mục `~/.node-red`, rồi tắt bằng Ctrl+C:
```bash
node-red
```
Cài đúng bản dashboard mà flow gốc dùng:
```bash
cd ~/.node-red && npm install node-red-dashboard@3.6.6
```
Chạy lại `node-red`, mở trình duyệt:
- Trang sửa flow: `http://localhost:1880`
- Trang dashboard: `http://localhost:1880/ui`

---

## Bước 2 – Tạo repo nhóm (Kiệt, tuần 2)

1. Vào repo gốc trên GitHub `Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT`, bấm **Fork** về tài khoản của nhóm.
2. Clone về máy và tạo nhánh làm việc từ đúng commit tham chiếu:
   ```bash
   git clone https://github.com/<tai-khoan-nhom>/ESP32-DHT22-NodeRED-ThingSpeak-IoT.git
   ```
   ```bash
   cd ESP32-DHT22-NodeRED-ThingSpeak-IoT && git checkout -b nhom4 99c82bb
   ```
3. Thêm các thư mục của nhóm:
   ```
   firmware/b4_fan_control/b4_fan_control.ino   <- file đi kèm hướng dẫn
   nodered/flow_b4.json                         <- file đi kèm hướng dẫn
   docs/   (sơ đồ nối dây, log, ảnh, bảng kết quả)
   ```
4. **Giữ nguyên file LICENSE** của tác giả (giấy phép MIT yêu cầu vậy). Trong README ghi rõ: "dự án phát triển từ repo … commit 99c82bb".
5. Mời 3 bạn còn lại làm collaborator. Mỗi người làm xong việc thì commit kèm mã việc, ví dụ `git commit -m "3.1: doi DHT sang GPIO27"`.

---

## Bước 3 – B3: Tái hiện luồng giám sát (tuần 3–4)

### 3.1 Nối dây DHT22 (Tiến Anh)

Cắm DHT22 lên board test. Nhìn từ mặt có lỗ, chân 1 ở bên trái.

| Chân DHT22 | Kit ESP32 |
|---|---|
| 1 – VCC | **3V3** |
| 2 – DATA | **D27** |
| 3 | bỏ trống |
| 4 – GND | **GND** |

- Cắm thêm **trở 10 kΩ giữa chân 1 và chân 2**. Đây là trở kéo, bắt buộc với loại 4 chân.
- **Không cấp 5 V cho DHT22** trong mạch này: trở kéo sẽ đưa 5 V vào chân ESP32, vốn chỉ chịu 3,3 V.
- Chụp ảnh mạch và vẽ sơ đồ nối dây, lưu vào `docs/`.

### 3.2 Sửa firmware gốc (Kiệt)

Mở `Arduino_code/ESP32_DHT22_MQTT.ino` của repo gốc, **chỉ sửa 5 chỗ**:

| Dòng trong code gốc | Sửa thành | Lý do |
|---|---|---|
| `const char* ssid = "Wokwi-GUEST";` | tên Wi-Fi thật | code gốc viết cho mô phỏng Wokwi |
| `const char* password = "";` | mật khẩu Wi-Fi | |
| `const char* mqtt_server = "broker.hivemq.com";` | IP laptop, ví dụ `"192.168.1.10"` | dùng Mosquitto trong LAN |
| `const int DHT_PIN = 9;` | `const int DHT_PIN = 27;` | GPIO9 nối với flash |
| `if (now - lastMsg > 2000)` | `if (now - lastMsg > 3000)` | YC01: đọc mỗi 3 s |

> **Wi-Fi phải là 2,4 GHz.** ESP32 không bắt được 5 GHz. Wi-Fi trường thường chặn kết nối giữa các thiết bị, nên **phát hotspot từ điện thoại** cho cả laptop và ESP32 cùng vào là chắc nhất.

Nạp code (nút **Upload**). Nếu treo ở dòng `Connecting........` thì **giữ nút BOOT** trên kit cho tới khi bắt đầu nạp.

Mở **Serial Monitor**, chọn **115200 baud**. Đúng thì sẽ thấy:
```
WiFi Connected
IP Address: 192.168.x.x
Connecting to MQTT... Connected
------------------------
Temperature: 27.40
Humidity: 65.10
```
Đồng thời terminal đang chạy `mosquitto_sub` sẽ thấy các dòng `iotfrontier/temperature 27.40`.

👉 **YC01:** để chạy 60 giây, copy toàn bộ log Serial lưu vào `docs/log_yc01.txt`, đếm số cặp số đo hợp lệ (cần ≥ 18/20).

### 3.3 Import flow gốc (Kiên)

1. Ở `http://localhost:1880`: **Menu (≡) → Import**, chọn file `NodeRed/flows.json` của repo → **Import**.
2. Bấm đúp node **mqtt in** → bấm biểu tượng bút chì cạnh ô Server → đổi `broker.hivemq.com` thành **`localhost`**, cổng 1883.
3. Nhánh ThingSpeak (các node `join → function → delay → http request`): chọn cả 4 node rồi bấm **Disable** (hoặc xóa đi), vì nhóm demo trong LAN và không có API key.
4. Bấm đúp từng **gauge** → ô *Units* đang ghi `units`, sửa thành **`°C`** và **`%RH`** (YC02).
5. Bấm **Deploy** → mở `http://localhost:1880/ui` → thấy 2 đồng hồ nhảy số.

👉 **YC02:** đặt cửa sổ dashboard cạnh terminal `mosquitto_sub`, quay video/chụp ảnh cho thấy số giống nhau.

### 3.4 Chốt mốc B3 (Đức Anh)

Gom log, sơ đồ, video vào `docs/`, rồi:
```bash
git add . && git commit -m "B3: baseline chay tren kit that"
```
```bash
git tag baseline && git push origin nhom4 --tags
```

---

## Bước 4 – B4: Thêm quạt và logic điều khiển (tuần 5–7)

### 4.1 Nối relay và quạt (Tiến Anh)

Gạt jumper trên module relay sang **High (H)**.

| Từ | Nối tới |
|---|---|
| Relay **IN** | ESP32 **D26** |
| Relay **5V (VCC)** | ESP32 **VIN** |
| Relay **GND** | ESP32 **GND** (chân GND còn lại) |
| Adapter 5 V, dây **+** | Relay **COM** |
| Relay **NO** | Quạt dây **đỏ** |
| Adapter 5 V, dây **−** | Quạt dây **đen** (nối bằng SPL-2) |

- Quạt dùng adapter riêng, không lấy điện từ kit. Tiếp điểm relay cách ly nên không cần nối chung GND với ESP32.
- Đo hoặc xem kỹ dây nào là + của adapter trước khi nối quạt.

**Nếu relay không đóng, hoặc đóng mãi không nhả:** mức 3,3 V không đủ cho module. Dùng đồ dự phòng:
1. Gạt jumper sang **Low (L)**, rút dây D26 khỏi IN.
2. Transistor 2N2222: chân **E → GND** của ESP32, chân **C → IN** của relay, chân **B → trở 1 kΩ → D26**. Tra thứ tự chân theo datasheet của con mua được.
3. Giữ nguyên firmware (`RELAY_ACTIVE_LOW = false`).

### 4.2 Nạp firmware B4 (Kiệt)

1. Mở `firmware/b4_fan_control/b4_fan_control.ino`.
2. Sửa phần **CẤU HÌNH** ở đầu file: `WIFI_SSID`, `WIFI_PASS`, `MQTT_HOST` (IP laptop).
3. **Lần đầu để `#define TEST_MODE 1`.** Khi đó ESP32 không đọc cảm biến mà tự chạy chuỗi nhiệt độ giả `29 → 30,5 → 29,5 → 28,5 °C`, mỗi giá trị 3 giây. Serial Monitor phải ra:
   ```
   T=29.00 C ... quat=TAT
   T=30.50 C ... quat=BAT
   T=29.50 C ... quat=BAT
   T=28.50 C ... quat=TAT
   ```
   Relay phải kêu "tách" và quạt quay đúng lúc `BAT`.
   - **Quạt chạy ngược** (in ra BAT mà quạt đứng): đổi `RELAY_ACTIVE_LOW` từ `false` thành `true`.
   - 👉 Đây là **YC03**: lưu log và quay video.
4. Đạt rồi thì đổi về `#define TEST_MODE 0` và nạp lại để đọc DHT22 thật.

**Code B4 khác bản gốc ở đâu** (khi bị hỏi thì giải thích được):
- Bỏ `reconnect()` có `while` + `delay(5000)`. Thay bằng `tryMqtt()`: mỗi lần chỉ thử kết nối **một lần**, cách nhau 5 giây, rồi quay về `loop()` ngay.
- Đọc cảm biến theo `millis()` 3 giây/lần, không dùng `delay()`.
- Quyết định bật/tắt quạt nằm trong `controlStep()` trên ESP32. MQTT chỉ dùng để **báo cáo**.
- Trạng thái quạt và cảm biến gửi với cờ **retain**, nên dashboard mở lên hay broker chạy lại là thấy ngay trạng thái hiện tại.

### 4.3 Dashboard B4 (Kiên)

1. Node-RED → **Import** → chọn `nodered/flow_b4.json` → **Import** → **Deploy**.
2. Flow mới nằm ở tab *Nhom 4 – Nhiet am + quat*. Dashboard có 2 đồng hồ (°C, %RH), biểu đồ nhiệt độ 10 phút, ô **Quạt** (ON/OFF) và ô **Cảm biến** (OK/SENSOR_ERROR).
3. Nếu flow gốc ở B3 vẫn đang chạy thì **Disable** tab đó cho đỡ trùng.

---

## Bước 5 – Kiểm thử YC01–YC05 (Đức Anh, tuần 8–9)

Mỗi YC lưu **log + ảnh/video** vào `docs/` và điền vào bảng kết quả.

| YC | Cách làm | Đạt khi |
|---|---|---|
| **YC01** | Serial Monitor chạy 60 s, lưu log | ≥ 18/20 dòng `T=… H=…` hợp lệ |
| **YC02** | So dashboard với `mosquitto_sub -h localhost -t 'iotfrontier/#' -v` | Số giống nhau, có °C và %RH |
| **YC03** | `TEST_MODE 1`, xem log + quạt | TẮT → BẬT → BẬT → TẮT |
| **YC04** | (1) Dừng broker: `sudo systemctl stop mosquitto`. (2) Hơ **máy sấy tóc để xa** cho cảm biến lên ≥ 30 °C. (3) Bật lại: `sudo systemctl start mosquitto` | Ở bước 2 Serial ghi `mqtt=mat` nhưng quạt vẫn **BẬT**. Bật lại broker thì trong khoảng 5 s ô Quạt trên dashboard hiện **ON** |
| **YC05** | Rút dây DATA của DHT22 khoảng 15 s rồi cắm lại | Sau 3 lần `[DHT] Doc loi` (~9 s) thì quạt tắt, dashboard hiện `SENSOR_ERROR`. Cắm lại thì về `OK` |

Mẫu bảng kết quả:

| YC | Ngày thử | Người thử | Kết quả | Đạt/Không | File minh chứng |
|---|---|---|---|---|---|
| YC01 | | | …/20 mẫu hợp lệ | | docs/log_yc01.txt |

Nếu mượn được nhiệt ẩm kế (việc 5.2): đặt sát DHT22, mỗi 5 phút ghi một cặp số, khoảng 10 cặp, rồi tính sai lệch giống bài báo.

---

## Lỗi thường gặp

| Hiện tượng | Nguyên nhân hay gặp | Cách sửa |
|---|---|---|
| Không thấy cổng `/dev/ttyUSB0` | Cáp chỉ sạc | Đổi cáp có truyền dữ liệu |
| `Permission denied` khi nạp | Chưa vào nhóm dialout | Làm lại bước 1.1 mục 5, đăng nhập lại |
| Nạp kẹt ở `Connecting....` | Kit không tự vào chế độ nạp | Giữ nút **BOOT** khi bắt đầu nạp |
| Kẹt ở `Connecting to WiFi....` | Wi-Fi 5 GHz hoặc sai mật khẩu | Dùng 2,4 GHz / hotspot điện thoại |
| `Failed, rc=-2` | ESP32 không tới được broker | Sai IP; Mosquitto chưa mở LAN (bước 1.2); tường lửa; Wi-Fi trường chặn → dùng hotspot |
| `Failed to read DHT22` / `TIMEOUT` liên tục | Sai chân, thiếu trở kéo, dây lỏng | Kiểm tra IO27, thêm 10 kΩ giữa VCC và DATA, không cấp 5 V |
| ESP32 reset khi quạt bật | Sụt áp | Quạt phải dùng adapter riêng (bước 4.1) |
| Quạt chạy ngược logic | Relay kích mức thấp/cao khác | Đổi `RELAY_ACTIVE_LOW` |
| Dashboard không có số | Node mqtt in báo *disconnected* | Server trong node đặt `localhost`, bấm Deploy lại |

---

## Còn chưa kiểm chứng

- Firmware và flow **chưa được nạp/chạy thử trên phần cứng thật**. Code viết theo API của PubSubClient và DHTesp, nhưng máy viết hướng dẫn không có Arduino IDE để biên dịch. Lần nạp đầu có thể còn lỗi nhỏ: đọc thông báo lỗi trong Arduino IDE rồi sửa.
- Khi laptop tắt hẳn hoặc rời mạng (chứ không chỉ dừng Mosquitto), lệnh `mqtt.connect()` có thể treo vài giây mỗi lần thử. Quạt vẫn được điều khiển, chỉ là chu kỳ đọc bị giãn ra. Kịch bản YC04 (dừng broker) không bị ảnh hưởng vì broker từ chối kết nối ngay.
