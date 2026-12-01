# Báo cáo BTVN buổi 1 — Hệ thống nhúng

**Đề tài:** Giám sát nhiệt độ, độ ẩm qua MQTT và điều khiển quạt tự động bằng ESP32  
**Phương án thực hiện:** Phương án 1 — Tham khảo sản phẩm thương mại  
**Sản phẩm tham chiếu:** SONOFF TH Origin  
**Nhóm:** …  **Thành viên:** …

## 1. Mục tiêu đề tài

Nhóm xây dựng một thiết bị đo nhiệt độ và độ ẩm trong phòng bằng ESP32 và DHT22. Thiết bị gửi số đo qua MQTT để người dùng theo dõi trên dashboard Node‑RED. Khi nhiệt độ vượt ngưỡng, ESP32 tự bật quạt DC 5 V. Khi nhiệt độ giảm xuống ngưỡng tắt, ESP32 tự tắt quạt và cập nhật trạng thái lên dashboard.

Đề tài có hai mốc chính. **B3** tái hiện luồng đo và hiển thị từ một repo GitHub có giấy phép MIT. **B4** bổ sung điều khiển quạt tại chỗ và kiểm tra khả năng duy trì điều khiển khi mất kết nối với broker.

## 2. Khảo sát sản phẩm thương mại

| Sản phẩm | Tính năng chính | Ưu điểm | Hạn chế so với phạm vi đồ án |
|---|---|---|---|
| **SONOFF TH Origin** — THR316/THR320 | Dùng ESP32 và Wi‑Fi 2,4 GHz. Đo nhiệt độ, độ ẩm với đầu dò THS01. Đóng/ngắt tải theo nhiệt độ, độ ẩm hoặc lịch. Xem và xuất lịch sử đo qua ứng dụng. | Có đủ chuỗi chức năng **đo → giám sát → điều khiển tải**. Đặc tả công khai cho phép xác định rõ phần nhóm cần tái hiện. | Bản thương mại làm việc với điện lưới 100–240 V AC, định mức tối đa 16 A hoặc 20 A tùy phiên bản. Nguyên mẫu của nhóm dùng quạt DC 5 V. [Đặc tả SONOFF TH Origin](https://sonoff.tech/en-us/products/sonoff-th-origin-smart-temperature-and-humidity-monitoring-switch) |
| **SONOFF TH Elite** — THR316D/THR320D | Giám sát và đóng/ngắt tải theo ngưỡng, có thêm màn hình LCD hiển thị tại thiết bị. | Có thể đọc số đo ngay tại chỗ. Phù hợp để tham khảo nếu nhóm bổ sung màn hình sau khi hoàn thành bản cơ bản. | Tái hiện cả LCD làm tăng phần cứng và khối lượng tích hợp. [Đặc tả SONOFF TH Elite](https://sonoff.tech/en-us/products/sonoff-th-elite-smart-temperature-and-humidity-monitoring-switch) |
| **TP-Link Tapo T315** | Đo nhiệt độ và độ ẩm, hiển thị trên màn hình E‑ink 2,7 inch. Các tính năng giám sát từ xa và tự động hóa cần Tapo Hub. | Giao diện hiển thị hai thông số rõ ràng, phù hợp để tham khảo cách trình bày dữ liệu. | Tự động hóa tải cần thêm Hub và thiết bị đóng/ngắt tương thích. [Đặc tả Tapo T315](https://www.tp-link.com/vn/smart-home/smart-sensor/tapo-t315/) |

**Kết luận khảo sát.** Nhóm chọn **SONOFF TH Origin** vì chức năng cốt lõi sát với bài toán cần làm và có thể demo bằng một kit ESP32, một cảm biến và một quạt. Nhóm kế thừa chức năng đo, giám sát và điều khiển theo ngưỡng. **DHT22, MQTT và Node‑RED** là các lựa chọn triển khai của nguyên mẫu. Mã nguồn tái hiện được lấy từ repo MIT độc lập.

## 3. Khảo sát bài báo và GitHub

### 3.1. Bài báo khoa học được chọn

Farras Abiyyu Hilmy, Rizal A. Duyo và Ichsan Mahjud (2026), *Implementasi Sistem Monitoring Suhu dan Kelembaban di Ruang Server Berbasis ESP32 dengan Protokol MQTT dan Integrasi Node-RED di PT Semen Tonasa*, **Global Research and Innovation Journal**, 2(1), 1668–1677.

Nghiên cứu dùng **ESP32 và DHT22** để đo nhiệt độ, độ ẩm trong phòng máy, gửi dữ liệu qua **MQTT** và hiển thị trên **Node‑RED**. Hệ thống gửi cảnh báo WhatsApp khi nhiệt độ vượt 25 °C. Các tác giả báo cáo độ trễ thông báo trung bình khoảng 12 giây và sai lệch nhiệt độ từ 0,1 đến 0,8 °C so với thiết bị đối chiếu. [Bài báo](https://journaledutech.com/index.php/great/article/view/1158)

Nhóm kế thừa **kiến trúc truyền dữ liệu và cách thử tình huống vượt ngưỡng**. Nếu mượn được nhiệt ẩm kế, nhóm sẽ đặt hai thiết bị cạnh nhau, ghi các cặp số đo cùng thời điểm và tính sai lệch. Ngưỡng điều khiển quạt và kết quả đo của nguyên mẫu sẽ được xác định qua thử nghiệm của nhóm.

### 3.2. Mã nguồn GitHub được chọn

**Repo:** `Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT`  
**Phiên bản tham chiếu:** Commit `99c82bb`  
**Giấy phép:** MIT

Repo có firmware `Arduino_code/ESP32_DHT22_MQTT.ino`, sơ đồ nối dây, hướng dẫn triển khai và file `NodeRed/flows.json` để import. Nhóm đã đối chiếu mã nguồn và cấu hình, xác nhận hai topic mà firmware gửi trùng với hai topic mà flow đăng ký nhận. Flow gốc hiển thị hai đồng hồ đo và có nhánh gửi dữ liệu lên ThingSpeak. Đường tái hiện buổi đầu dùng hai đồng hồ đo trên Node‑RED. [Repo tại commit tham chiếu](https://github.com/Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT/tree/99c82bb1828153d795e94559b72d79948de2dfbc) · [Firmware](https://github.com/Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT/blob/99c82bb1828153d795e94559b72d79948de2dfbc/Arduino_code/ESP32_DHT22_MQTT.ino) · [Flow Node‑RED](https://github.com/Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT/blob/99c82bb1828153d795e94559b72d79948de2dfbc/NodeRed/flows.json)

**Lý do ghép hai nguồn.** Bài báo và repo sử dụng cùng bốn thành phần **ESP32, DHT22, MQTT và Node‑RED**. Repo cung cấp mã và cấu hình để tái hiện luồng đo. Bài báo cung cấp cách xây dựng kịch bản kiểm thử. Phần nhóm bổ sung là điều khiển một tải thực và kiểm tra hành vi của thiết bị khi mất kết nối.

## 4. Đặc tả hệ thống của nhóm

**Phần cứng:** ESP32‑DevKitC V4 với ESP32‑WROOM‑32E, module DHT22, quạt DC 5 V và module relay có ngõ vào tương thích mức logic 3,3 V. DHT22 giao tiếp với ESP32 qua một chân dữ liệu số. ESP32 điều khiển relay qua GPIO và truyền số đo đến Node‑RED qua Wi‑Fi/MQTT. Máy tính chạy broker MQTT và Node‑RED trong cùng mạng nội bộ. [Sơ đồ chân ESP32‑DevKitC](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) · [Tài liệu DHT22](https://learn.adafruit.com/dht/overview)

| Mã | Yêu cầu | Tiêu chí nghiệm thu |
|---|---|---|
| **YC01** | Đọc nhiệt độ và độ ẩm mỗi **3 giây**. Xuất số đo qua Serial để kiểm tra. | Ghi được log trong 60 giây và có ít nhất 18 cặp số đo hợp lệ trong 20 lần đọc. |
| **YC02** | Gửi nhiệt độ và độ ẩm qua MQTT. Node‑RED hiển thị hai số đo kèm đơn vị **°C** và **%RH**. | Hai giá trị trên dashboard khớp với bản tin MQTT nhận được. |
| **YC03** | ESP32 bật quạt khi nhiệt độ **≥ 30 °C**, tắt khi **≤ 29 °C** và giữ trạng thái trong vùng giữa hai ngưỡng. Quạt khởi động ở trạng thái tắt. | Với chuỗi `29 → 30,5 → 29,5 → 28,5 °C`, trạng thái quạt lần lượt là `tắt → bật → bật → tắt`. |
| **YC04** | Gửi trạng thái quạt lên dashboard. Vòng đọc cảm biến và điều khiển quạt tiếp tục chạy trong lúc ESP32 thử kết nối lại MQTT. | Dừng broker và thử vượt ngưỡng. Quạt vẫn chuyển trạng thái đúng. Khi broker hoạt động trở lại, dashboard nhận được trạng thái hiện tại. |
| **YC05** | Báo lỗi khi mất dữ liệu cảm biến. Sau **3 lần đọc lỗi liên tiếp**, ESP32 tắt quạt của mô hình và ghi trạng thái lỗi. | Ngắt tín hiệu DHT22 để kiểm tra log và trạng thái quạt. Khi có mẫu hợp lệ trở lại, ESP32 tiếp tục xét ngưỡng. |

**Trình tự thực hiện B3.** Ghi lại commit tham chiếu và phiên bản các thư viện. Đổi chân dữ liệu DHT22 từ `GPIO9` sang `GPIO27` vì GPIO9 trên bo đã chọn được dùng cho bộ nhớ flash. Nạp firmware và kiểm tra số đo qua Serial, sau đó import `flows.json` và cấu hình cùng broker, cùng topic ở cả hai đầu. Flow gốc dùng `node-red-dashboard` 3.6.6. Nhóm dùng phiên bản này cho lần tái hiện và lưu lại cấu hình. Đầu ra là tag `baseline`, sơ đồ nối dây, log và video dashboard cập nhật. [Sơ đồ chân Espressif](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) · [Cấu hình flow gốc](https://github.com/Tannishitha/ESP32-DHT22-NodeRED-ThingSpeak-IoT/blob/99c82bb1828153d795e94559b72d79948de2dfbc/NodeRed/flows.json)

**Trình tự thực hiện B4.** Thêm relay và quạt, viết logic hai ngưỡng, sau đó chuyển việc thử kết nối lại MQTT sang cơ chế có lịch để chương trình vẫn đọc cảm biến và điều khiển quạt. Thử riêng logic bằng chuỗi nhiệt độ định trước rồi chạy trên phần cứng. OLED, bật/tắt từ xa và thông báo điện thoại là phần mở rộng sau khi các yêu cầu trên đã đạt.
