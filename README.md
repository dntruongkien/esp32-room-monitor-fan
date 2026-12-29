# Giám sát môi trường và điều khiển quạt tự động bằng ESP32 và Edge AI

Đồ án môn Thiết kế hệ thống nhúng, tham khảo chức năng của SONOFF TH Origin. DHT22 đo nhiệt độ và độ ẩm trong phòng. Raspberry Pi 4 nhận diện người từ camera IP và báo cho ESP32 qua MQTT. ESP32 bật quạt khi phòng nóng **và** có người, hiển thị tại chỗ trên OLED và gửi số đo lên bảng theo dõi Node-RED. Ảnh chỉ xử lý trên Pi, không gửi lên cloud.

Báo cáo cuối: [docs/Bao-cao-Nhom4.docx](docs/Bao-cao-Nhom4.docx). Slide bảo vệ: [docs/slides/Slide_bao_cao_Nhom4.pptx](docs/slides/Slide_bao_cao_Nhom4.pptx).

## Luật điều khiển quạt 

| Tình huống | Người trong phòng | Nhiệt độ | Quạt |
| --- | --- | --- | --- |
| Mất Wi-Fi/MQTT, quá 5 s không có tin từ Pi, hoặc DHT22 lỗi | Không rõ | Bất kỳ | Tắt |
| Phòng trống | Không | Bất kỳ | Tắt |
| Có người, phòng nóng | Có | Từ 18 °C trở lên | Bật |
| Có người, nhiệt độ ở giữa | Có | Trên 16 °C và dưới 18 °C | Giữ trạng thái trước đó |
| Có người, phòng đã mát | Có | Từ 16 °C trở xuống | Tắt |

ESP32 đọc DHT22 mỗi 3 giây. Pi xác nhận có người sau 1 giây và vắng người sau 3 giây, rồi gửi lại trạng thái mỗi 1 giây. Các mốc này là hằng số ở đầu `b5_presence.ino` và `presence_detector.py`. Khi demo, nhóm tăng thời gian chờ lên 5 giây và 15 giây, nên một số trang slide ghi hai số này.

## Cấu trúc thư mục và chức năng từng file

```
esp32-edge-ai-fan-control/
├── README.md
├── docs/            Báo cáo, hướng dẫn, sơ đồ nối dây, slide, script thuyết trình
├── firmware/        Code nạp cho ESP32 (Arduino IDE)
├── nodered/         Flow nhập vào Node-RED (dashboard)
└── pi/              Code chạy trên Raspberry Pi 4 (phát hiện người)
```

| File | Loại | Chức năng |
| --- | --- | --- |
| `README.md` | Tài liệu | Giới thiệu đồ án, luật điều khiển, topic MQTT, bảng thống kê file này |
| `LICENSE` | Giấy phép | Giấy phép MIT của repo tham chiếu, giữ nguyên bản |
| `docs/Bao-cao-Nhom4.docx` | Báo cáo | Báo cáo cuối của đồ án: khảo sát, thiết kế, kiểm thử, kết quả |
| `docs/slides/Slide_bao_cao_Nhom4.pptx` | Slide | Slide bảo vệ cuối (35 trang), yêu cầu FR01–FR06 và NFR01–NFR06 |
| `docs/Bao_cao_BTVN_buoi_1_SONOFF.md` | Báo cáo | Khảo sát sản phẩm (SONOFF TH Origin, TH Elite, Tapo T315), bài báo, repo GitHub, đặc tả YC01–YC05 |
| `docs/slides/BTVN-buoi-1-Giam-sat-nhiet-am-ESP32.pptx` | Slide | Slide thuyết trình BTVN buổi 1: khảo sát, kiến trúc, logic quạt, kế hoạch và phân công |
| `docs/Script-thuyet-trinh-BTVN-buoi-1.md` | Tài liệu | Lời thuyết trình cho từng slide, chia người nói, câu hỏi dự kiến và cách trả lời |
| `docs/Huong-dan-bat-dau-du-an.md` | Hướng dẫn | Danh sách linh kiện, cài Arduino IDE / Mosquitto / Node-RED, nạp firmware, lỗi thường gặp |
| `docs/Huong-dan-phat-hien-nguoi.md` | Hướng dẫn | Cài Raspberry Pi 4, lấy hình camera IP (RTSP), cài YOLO, nạp firmware, kiểm thử YC06–YC09 |
| `docs/So-Do-Phan-Cung.md` | Hướng dẫn | Sơ đồ nối dây: DHT22, OLED, relay, quạt |
| `firmware/b5_presence/b5_presence.ino` | Code ESP32 | Nhận ON/OFF từ Pi, bật quạt khi có người và từ 18 °C, tắt từ 16 °C trở xuống. Lọc lỗi DHT22 (timeout, sai checksum, ngoài dải đo, nhảy vọt, đứng yên), hiển thị OLED, gửi JSON |
| `nodered/flow_b5.json` | Flow Node-RED | Dashboard: nhiệt độ, độ ẩm, biểu đồ, quạt, người trong phòng, tín hiệu từ Pi. Có hai nút gửi ON/OFF bằng tay để thử |
| `pi/presence_detector.py` | Code Python | Chạy trên Pi 4: lấy hình RTSP, nhận diện người bằng YOLO11n (NCNN), lọc theo thời gian, gửi `ON` / `OFF` qua MQTT |
| `pi/.env.example` | Cấu hình | File mẫu. Chép thành `.env` rồi điền địa chỉ camera, đường dẫn mô hình, IP broker |
| `pi/presence.service` | Cấu hình | Dịch vụ systemd để `presence_detector.py` tự chạy khi bật Pi |
| `.gitignore` | Cấu hình | Không đưa lên Git: file mô hình YOLO, file `.env` chứa mật khẩu camera, file tạm |

## Topic MQTT

| Topic | Gửi từ | Nội dung | Chu kỳ |
| --- | --- | --- | --- |
| `phong/quat/heartbeat` | Pi 4 → ESP32 | `ON` (có người) / `OFF` (vắng), không retain | Mỗi 1 s và khi đổi trạng thái |
| `phong/quat/heartbeat` | Broker → ESP32 | `OFF` (Last Will) khi Pi mất kết nối đột ngột | Khi có sự cố |
| `home/room/telemetry` | ESP32 → Node-RED | JSON số đo và trạng thái | Mỗi 3 s, khi số đo hợp lệ |

```json
{"temp":21.30,"hum":45.50,"person":1,"fan":1,"ai_online":1}
```

| Trường | Ý nghĩa |
| --- | --- |
| `temp`, `hum` | Nhiệt độ (°C), độ ẩm (%RH) |
| `person` | 1: có người |
| `fan` | 1: ESP32 đang ra lệnh bật quạt (không xác nhận quạt có quay thật) |
| `ai_online` | 1: còn nhận tin từ Pi. Khi bằng 0 thì chưa biết phòng có người hay không |

## Bắt đầu nhanh

1. Nối mạch theo [docs/So-Do-Phan-Cung.md](docs/So-Do-Phan-Cung.md).
2. Cài Mosquitto, Node-RED và YOLO trên Pi 4 theo [docs/Huong-dan-phat-hien-nguoi.md](docs/Huong-dan-phat-hien-nguoi.md).
3. Trên Pi, chép `pi/.env.example` thành `.env` cạnh `presence_detector.py`, điền địa chỉ camera rồi chạy script.
4. Mở `firmware/b5_presence/b5_presence.ino`, kiểm tra Wi-Fi và `MQTT_HOST` (IP của Pi), nạp cho ESP32.
5. Nhập `nodered/flow_b5.json` vào Node-RED, xem dashboard ở `http://<IP của Pi>:1880/ui`.

Mật khẩu camera chỉ để trong file `.env` trên Pi. File này đã có trong `.gitignore`.

## Nguồn tham khảo và giấy phép

- Phần đọc DHT22 và gửi MQTT phát triển từ repo [Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT](https://github.com/Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT/tree/99c82bb1828153d795e94559b72d79948de2dfbc), giấy phép MIT, Copyright (c) 2026 Tannishitha L G. Toàn văn ở file [LICENSE](LICENSE).
- Bài báo: F. A. Hilmy, R. A. Duyo, I. Mahjud (2026), *Global Research and Innovation Journal*, 2(1), 1668–1677.
- Mô hình nhận diện người: YOLO11n của Ultralytics, huấn luyện sẵn trên bộ dữ liệu COCO, sau đó nhóm tinh chỉnh trên 291 ảnh chụp từ camera trong phòng (mục 6.6 của báo cáo). File mô hình không nằm trong repo.

## Làm việc nhóm

Mỗi thành viên nhận đầu việc trên GitHub Issues, làm trên nhánh riêng và mở pull request về nhánh main để nhóm xem lại mã hoặc kết quả thử nghiệm.
