# Sơ đồ nối dây bản B5

Khớp với `firmware/b5_presence/b5_presence.ino`, Bảng 4.5 của báo cáo và trang 26 của slide bảo vệ.

> Bản B4 dùng chân khác (DHT22 ở GPIO27, relay ở GPIO26, không có OLED). Nối dây cho B4 xem `Huong-dan-bat-dau-du-an.md`.

## Phía ESP32

| Chân ESP32 | Nối tới | Ghi chú |
|---|---|---|
| GPIO23 | DHT22 **out** | Dữ liệu một dây |
| GPIO32 | Relay **IN** | Jumper gạt sang **H**: mức cao là đóng |
| GPIO19 | OLED **SDA** | I2C, địa chỉ 0x3C |
| GPIO18 | OLED **SCL** | I2C |
| 3V3 | DHT22 **+**, OLED **VCC** | Không cấp 5 V |
| 5V | Relay **DC+** | Nguồn cho cuộn dây |
| GND | DHT22 **−**, OLED **GND**, relay **DC−** | Chung mass |

## Phía quạt

| Từ | Nối tới |
|---|---|
| Adapter 5 V, dây **+** | Relay **COM** |
| Relay **NO** | Quạt, dây **+** |
| Adapter 5 V, dây **−** | Quạt, dây **−** |

Quạt dùng adapter riêng, không lấy điện từ ESP32. Chỉ dùng tải DC điện áp thấp.

```
            +-----------+
DHT22 out --| GPIO23    |
OLED SDA ---| GPIO19    |
OLED SCL ---| GPIO18    |
            |   ESP32   |
relay IN ---| GPIO32    |
relay DC+ --| 5V        |
DHT22, OLED-| 3V3       |
GND chung --| GND       |
            +-----------+

Adapter 5 V (+) ---- COM [relay] NO ---- quạt (+)
Adapter 5 V (-) ------------------------ quạt (-)
```

## Vì sao chọn các chân này

- Không dùng GPIO6–11 vì các chân này nối bộ nhớ flash. Code mẫu dùng GPIO9 nên phải đổi.
- Tránh các chân GPIO0, 2, 5, 12, 15 vì chúng ảnh hưởng tới lúc ESP32 khởi động.

## Kiểm tra trước khi cấp điện

1. Đọc nhãn in trên module DHT22 và OLED, vì thứ tự chân khác nhau tùy hãng.
2. Kiểm tra dây nào là **+** của adapter.
3. Jumper relay đang ở **H**. Nếu quạt chạy ngược (OLED báo tắt mà quạt quay) thì kiểm tra lại jumper, hoặc đổi `RELAY_ACTIVE_LOW` thành `true`.
