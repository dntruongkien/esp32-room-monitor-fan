# Giám sát nhiệt độ, độ ẩm và điều khiển quạt bằng ESP32

Đồ án môn Thiết kế hệ thống nhúng, tham khảo chức năng của SONOFF TH Origin. DHT22 đo nhiệt độ và độ ẩm trong phòng. ESP32 gửi cả hai số đo qua MQTT lên bảng theo dõi Node-RED và dùng nhiệt độ để điều khiển quạt DC 5 V tại chỗ.

## Đặc tả dự kiến

| Nhiệt độ phòng | Trạng thái quạt |
| --- | --- |
| Từ 30 °C trở lên | Bật |
| Trên 29 °C và dưới 30 °C | Giữ trạng thái trước đó |
| Từ 29 °C trở xuống | Tắt |

ESP32 lấy mẫu mỗi 3 giây. Khi mất kết nối MQTT, thiết bị vẫn phải đọc cảm biến và điều khiển quạt.

## Các mốc thực hiện

- **B1–B2 · Khảo sát và đặc tả.** Xem [báo cáo BTVN buổi 1](docs/Bao_cao_BTVN_buoi_1_SONOFF.md) để tra cứu sản phẩm, bài báo, mã nguồn và tiêu chí nghiệm thu.
- **B3 · Tái hiện.** Chạy firmware ESP32 và nhập flow Node-RED từ [repo tham chiếu MIT tại phiên bản đã chọn](https://github.com/Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT/tree/99c82bb1828153d795e94559b72d79948de2dfbc). Đầu ra cần ghi nhận là hai số đo từ DHT22 xuất hiện trên dashboard.
- **B4 · Cải tiến.** Bổ sung điều khiển quạt bằng relay. Ghi lại kết quả thử tại hai ngưỡng và khi ngắt kết nối với MQTT broker.
- **B5 · Mở rộng: phát hiện người.** Raspberry Pi 4 nhận diện người từ camera IP bằng YOLO (chạy tại chỗ, không gửi ảnh lên cloud). Quạt chỉ bật khi phòng nóng **và** có người. Camera hoặc Pi hỏng thì ESP32 tự quay về điều khiển theo nhiệt độ như B4.

## Cấu trúc thư mục và chức năng từng file

```
esp32-room-monitor-fan/
├── README.md
├── docs/            Báo cáo, hướng dẫn, slide, script thuyết trình
├── firmware/        Code nạp cho ESP32 (Arduino IDE)
├── nodered/         Flow nhập vào Node-RED (dashboard)
└── pi/              Code chạy trên Raspberry Pi 4 (phát hiện người)
```

| File | Loại | Chức năng | Mốc |
| --- | --- | --- | --- |
| `README.md` | Tài liệu | Giới thiệu đồ án, đặc tả, các mốc, bảng thống kê file này | – |
| `docs/Bao_cao_BTVN_buoi_1_SONOFF.md` | Báo cáo | Khảo sát sản phẩm (SONOFF TH Origin, TH Elite, Tapo T315), bài báo, repo GitHub, đặc tả YC01–YC05 | B1–B2 |
| `docs/slides/BTVN-buoi-1-Giam-sat-nhiet-am-ESP32.pptx` | Slide | Slide thuyết trình BTVN buổi 1: khảo sát, kiến trúc, logic quạt, kế hoạch và phân công | B1–B2 |
| `docs/Script-thuyet-trinh-BTVN-buoi-1.md` | Tài liệu | Lời thuyết trình cho từng slide, chia người nói, câu hỏi dự kiến và cách trả lời | B1–B2 |
| `docs/Huong-dan-bat-dau-du-an.md` | Hướng dẫn | Danh sách linh kiện, cài Arduino IDE / Mosquitto / Node-RED, nối dây, nạp firmware, kiểm thử YC01–YC05, lỗi thường gặp | B3–B4 |
| `docs/Huong-dan-phat-hien-nguoi.md` | Hướng dẫn | Cài Raspberry Pi 4, lấy hình camera IP (RTSP), cài YOLO, nạp firmware B5, kiểm thử YC06–YC09 | B5 |
| `firmware/b4_fan_control/b4_fan_control.ino` | Code ESP32 | Đọc DHT22 mỗi 3 s, gửi MQTT, bật/tắt quạt theo 2 ngưỡng 30/29 °C, kết nối lại MQTT không chặn, tắt quạt khi cảm biến lỗi 3 lần. Có `TEST_MODE` chạy chuỗi nhiệt độ giả | B4 |
| `firmware/b5_presence/b5_presence.ino` | Code ESP32 | Như B4, thêm nhận trạng thái có người từ Pi; quạt bật khi nóng **và** có người; không rõ trạng thái thì chỉ xét nhiệt độ | B5 |
| `nodered/flow_b4.json` | Flow Node-RED | Dashboard: đồng hồ nhiệt độ (°C), độ ẩm (%RH), biểu đồ nhiệt độ, trạng thái quạt, trạng thái cảm biến | B4 |
| `nodered/flow_b5.json` | Flow Node-RED | Như B4, thêm ô người trong phòng, số người, chế độ điều khiển, trạng thái camera | B5 |
| `pi/presence_detector.py` | Code Python | Chạy trên Pi 4: lấy hình RTSP, nhận diện người bằng YOLOv8n, gửi `CO_NGUOI` / `KHONG_CO_NGUOI` / `KHONG_RO` qua MQTT | B5 |
| `pi/presence.service` | Cấu hình | Dịch vụ systemd để `presence_detector.py` tự chạy khi bật Pi | B5 |
| `.gitignore` | Cấu hình | Không đưa lên Git: file mô hình YOLO, file `.env` chứa mật khẩu camera, file tạm | – |

## Topic MQTT

| Topic | Gửi từ | Nội dung |
| --- | --- | --- |
| `iotfrontier/temperature` | ESP32 | Nhiệt độ (°C) |
| `iotfrontier/humidity` | ESP32 | Độ ẩm (%RH) |
| `iotfrontier/fan` | ESP32 | `ON` / `OFF` (retain) |
| `iotfrontier/status` | ESP32 | `OK` / `SENSOR_ERROR` (retain) |
| `iotfrontier/mode` | ESP32 (B5) | `NHIET_DO_VA_NGUOI` / `CHI_NHIET_DO` (retain) |
| `iotfrontier/presence` | Pi 4 (B5) | `CO_NGUOI` / `KHONG_CO_NGUOI` / `KHONG_RO` (retain) |
| `iotfrontier/presence/count` | Pi 4 (B5) | Số người thấy trong khung hình |
| `iotfrontier/camera` | Pi 4 (B5) | `ONLINE` / `OFFLINE` (retain) |

## Bắt đầu nhanh

1. Đọc `docs/Huong-dan-bat-dau-du-an.md`, mua linh kiện, nối mạch.
2. Mở `firmware/b4_fan_control/b4_fan_control.ino`, sửa phần **CẤU HÌNH** (Wi-Fi, IP broker), nạp cho ESP32.
3. Nhập `nodered/flow_b4.json` vào Node-RED, xem dashboard ở `http://<IP máy chạy Node-RED>:1880/ui`.
4. Phần mở rộng B5: làm theo `docs/Huong-dan-phat-hien-nguoi.md`.

**Không đưa mật khẩu Wi-Fi thật lên repo.** Sửa phần cấu hình trên máy mình, trước khi commit thì trả lại `TEN_WIFI` / `MAT_KHAU_WIFI`.

## Nguồn tham khảo và giấy phép

- Phần đọc DHT22 và gửi MQTT phát triển từ repo [Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT](https://github.com/Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT/tree/99c82bb1828153d795e94559b72d79948de2dfbc), giấy phép MIT, Copyright (c) 2026 Tannishitha L G.
- Bài báo: F. A. Hilmy, R. A. Duyo, I. Mahjud (2026), *Global Research and Innovation Journal*, 2(1), 1668–1677.
- Mô hình nhận diện người: YOLOv8n của Ultralytics, đã huấn luyện sẵn trên bộ dữ liệu COCO.

## Làm việc nhóm

Mỗi thành viên nhận đầu việc trên GitHub Issues, làm trên nhánh riêng và mở pull request về nhánh main để nhóm xem lại mã hoặc kết quả thử nghiệm.
