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

## Làm việc nhóm

Mỗi thành viên nhận đầu việc trên GitHub Issues, làm trên nhánh riêng và mở pull request về nhánh main để nhóm xem lại mã hoặc kết quả thử nghiệm.
