# Script thuyết trình – BTVN buổi 1
**Đề tài:** Giám sát nhiệt độ, độ ẩm và điều khiển quạt bằng ESP32
**Thời lượng dự kiến:** khoảng 11–12 phút (15 slide) + hỏi đáp

## Gợi ý chia người nói (nếu cả nhóm cùng lên)

Chia theo phần mỗi người phụ trách ở slide 14, để ai bị hỏi thì người đó trả lời được.

| Người nói | Slide | Nội dung | Thời gian |
|---|---|---|---|
| Vũ Tuấn Kiệt | 1–2 | Mở đầu, mục tiêu đề tài | ~1,5 phút |
| Đào Tiến Anh | 3–4 | Khảo sát sản phẩm thương mại | ~2,5 phút |
| Đoàn Trường Kiên | 5–7 | Bài báo, GitHub, kiến trúc | ~3 phút |
| Vũ Tuấn Kiệt | 8–9 | Logic quạt, tiêu chí nghiệm thu | ~2 phút |
| Nguyễn Đức Anh | 10–15 | Kế hoạch, phân công, tiến độ, kết thúc | ~3 phút |

Nếu chỉ một người trình bày thì đọc liền mạch, bỏ các câu chuyển người.

> Ký hiệu: **[Bấm]** = chuyển slide. Phần in nghiêng trong ngoặc là ghi chú cho người nói, không đọc.

---

## Slide 1 – Trang bìa (~30 giây)

Em chào thầy và các bạn. Nhóm em là nhóm 4, gồm bốn thành viên: Đào Tiến Anh, Nguyễn Đức Anh, Đoàn Trường Kiên và em là Vũ Tuấn Kiệt.

Hôm nay nhóm em trình bày bài tập về nhà buổi 1 cho đề tài *"Giám sát nhiệt độ, độ ẩm và điều khiển quạt bằng ESP32"*. Nhóm em chọn **phương án 1**, tức là lấy một sản phẩm thương mại làm chuẩn tham khảo. Sản phẩm nhóm em chọn là **SONOFF TH Origin**.

Bài trình bày có ba phần theo yêu cầu: khảo sát sản phẩm trên thị trường, khảo sát bài báo và GitHub, rồi kết luận và kế hoạch phát triển.

**[Bấm]**

## Slide 2 – Mục tiêu đề tài (~1 phút)

Mục tiêu của đề tài khá đơn giản: **đo nhiệt độ, độ ẩm trong phòng và tự bật quạt khi nhiệt độ vượt ngưỡng.**

Nhóm em chia đề tài thành hai mốc.

- **Mốc B3 – tái hiện luồng giám sát.** ESP32 đọc cảm biến DHT22, gửi dữ liệu qua giao thức MQTT, và người dùng xem số đo trên dashboard Node-RED. Phần này nhóm em không viết từ đầu mà tái hiện lại từ một repo GitHub có giấy phép MIT.
- **Mốc B4 – bổ sung điều khiển quạt.** ESP32 tự bật, tắt một quạt DC 5 V ngay tại chỗ theo nhiệt độ, rồi gửi trạng thái quạt lên dashboard.

Điểm nhóm em muốn nhấn mạnh là: **quyết định bật hay tắt quạt nằm trên ESP32**, nên kể cả khi mất kết nối mạng thì quạt vẫn chạy đúng.

*(Nếu đổi người:)* Tiếp theo, bạn Tiến Anh sẽ trình bày phần khảo sát sản phẩm.

**[Bấm]**

## Slide 3 – Khảo sát sản phẩm: So sánh thông số (~1,5 phút)

Nhóm em khảo sát ba sản phẩm cùng nhóm chức năng là đo nhiệt ẩm và tự động hóa: **SONOFF TH Origin, SONOFF TH Elite và TP-Link Tapo T315**. Số liệu trong bảng lấy từ trang chính thức của hãng.

Em đi qua vài dòng quan trọng:

- **Vi điều khiển:** hai sản phẩm SONOFF đều dùng **ESP32, Wi-Fi 2,4 GHz**, tức là cùng dòng chip với kit nhóm em đang có. Tapo T315 thì khác hẳn: nó dùng sóng **Sub-1G 868/922 MHz** và bắt buộc phải có Tapo Hub.
- **Cảm biến:** SONOFF dùng đầu dò rời cắm qua jack RJ9. Ví dụ THS01 đo nhiệt ẩm, WTS01 đo nhiệt độ nước, MS01 đo độ ẩm đất. Tapo dùng cảm biến tích hợp, khá chính xác: **±0,3 °C và ±3 %RH**.
- **Đóng/ngắt tải** là dòng quan trọng nhất. TH Origin có relay **16 A hoặc 20 A, chạy điện lưới 100–240 V**. TH Elite cũng 16/20 A nhưng là ngõ ra tiếp điểm khô. Còn **Tapo T315 không tự đóng ngắt tải được**, muốn bật quạt phải mua thêm ổ cắm thông minh.
- **Hiển thị:** TH Origin không có màn hình. TH Elite có LCD cập nhật 5 giây một lần. Tapo có màn hình E-ink 2,7 inch.
- **Tự động hóa và lịch sử:** SONOFF cho tạo 8 chương trình theo nhiệt độ, độ ẩm, giờ, và lưu lịch sử 6 tháng, xuất ra file Excel. Tapo lưu 2 năm nhưng cần Hub.
- **Giá:** TH Origin từ khoảng 13,5 USD, TH Elite từ khoảng 17 USD.

**[Bấm]**

## Slide 4 – Ưu điểm và hạn chế (~1 phút)

Từ bảng thông số, nhóm em tóm lại ưu và nhược của từng sản phẩm.

- **TH Origin:** ưu điểm lớn nhất là có **đủ chuỗi đo → giám sát → đóng ngắt tải trong một thiết bị**, dùng ESP32 và giá rẻ. Hạn chế là không có màn hình, phải dùng app eWeLink và tài khoản cloud, và nó làm việc với điện lưới nên không phù hợp để tái hiện y nguyên trên lớp.
- **TH Elite:** có thêm màn hình LCD để xem tại chỗ. Nhưng nếu tái hiện thì phải thêm phần cứng, mà phần lõi vẫn giống hệt TH Origin.
- **Tapo T315:** màn hình đẹp, chạy pin tới 2 năm. Nhưng nó **không tự điều khiển tải**, lại dùng sóng riêng nên rất khó tái hiện bằng ESP32.

Vì vậy nhóm em nhận xét: **TH Origin có chức năng gần với bài toán nhất**, vừa đo vừa tự đóng ngắt tải, lại chạy trên ESP32. Đây là lý do nhóm em chọn nó làm sản phẩm tham chiếu. Phần màn hình của TH Elite nhóm em để làm phần mở rộng nếu còn thời gian.

*(Nếu đổi người:)* Phần tiếp theo về bài báo và GitHub do bạn Kiên trình bày.

**[Bấm]**

## Slide 5 – Bài báo khoa học (~1 phút)

Về bài báo, nhóm em chọn nghiên cứu của **Hilmy, Duyo và Mahjud, đăng năm 2026 trên Global Research and Innovation Journal**. Nhóm tác giả làm hệ thống giám sát nhiệt độ, độ ẩm cho phòng server của công ty xi măng Semen Tonasa ở Indonesia. Lý do họ làm là phòng server từng nóng lên khoảng 40 °C làm hệ thống bị shutdown.

Hệ thống của họ dùng đúng bộ **ESP32 + DHT22**, gửi số đo qua **MQTT** lên **Node-RED**. Khi nhiệt độ vượt **25 °C**, hệ thống bật buzzer và gửi cảnh báo qua WhatsApp.

Hai kết quả chính tác giả báo cáo:
- **Độ trễ thông báo trung bình khoảng 12 giây.** Họ thử 8 lần, độ trễ nằm trong khoảng 8 đến 17 giây.
- **Sai lệch nhiệt độ 0,1–0,8 °C** so với nhiệt kế đối chiếu, vẫn nằm trong sai số của DHT22.

Cái nhóm em học được từ bài báo chủ yếu là **cách kiểm thử**: thử tình huống vượt ngưỡng, ghi lại thời điểm, và nếu mượn được nhiệt ẩm kế thì đặt cạnh cảm biến để tính sai lệch.

Nhóm em cũng thấy một hạn chế: trong bài báo, **logic so ngưỡng nằm ở Node-RED**. Nếu mất broker hay mất mạng thì hệ thống không cảnh báo được. Đề tài của nhóm em khắc phục đúng điểm này.

**[Bấm]**

## Slide 6 – GitHub và quy trình tái hiện B3 (~1 phút)

Về mã nguồn, nhóm em dùng repo **ESP32-DHT22-NodeRED-ThingSpeak-IoT** trên GitHub, giấy phép **MIT**. Nhóm em ghi lại commit **99c82bb** để lúc nào cũng tái hiện được đúng phiên bản đó.

Repo có sẵn firmware Arduino, file `flows.json` để import vào Node-RED và sơ đồ nối dây. Nhóm em đã đọc code và kiểm tra hai topic mà firmware gửi đi khớp với hai topic mà flow Node-RED nhận.

Quy trình tái hiện B3 gồm ba bước:

1. **Nạp firmware.** Code gốc để chân DHT22 ở **GPIO9**, nhưng trên kit ESP32-DevKitC thì GPIO9 nối với bộ nhớ flash, dùng là lỗi. Nên nhóm em đổi sang **GPIO27**, rồi kiểm tra số đo trên Serial Monitor.
2. **Nhập file flows.json.** Cài `node-red-dashboard` bản 3.6.6 đúng như flow gốc, rồi cấu hình cùng broker, cùng topic ở cả ESP32 và Node-RED.
3. **Đối chiếu đầu ra.** Dashboard hiện hai đồng hồ nhiệt độ và độ ẩm. Nhóm em lưu log, sơ đồ dây và gắn tag `baseline` trên GitHub.

*(Ghi chú thêm nếu thầy hỏi về code: code gốc viết cho mô phỏng Wokwi, dùng broker công khai HiveMQ, và hàm `reconnect()` dùng vòng `while` có `delay(5000)`. Mất broker là chương trình kẹt luôn, không đọc cảm biến nữa. Đây là chỗ nhóm em sửa ở B4.)*

**[Bấm]**

## Slide 7 – Kiến trúc và giao tiếp thiết bị (~1 phút)

Đây là kiến trúc hệ thống của nhóm em, em đi theo chiều mũi tên đỏ.

- **DHT22** đo nhiệt độ, độ ẩm, nối vào **ESP32 qua chân GPIO27**.
- **ESP32** lấy mẫu **3 giây một lần**. DHT22 chỉ cho đọc tối đa 2 giây một lần, nên 3 giây là có khoảng dư an toàn.
- ESP32 gửi dữ liệu qua **Wi-Fi** tới **broker MQTT**. Broker chuyển bản tin sang **Node-RED** để hiện lên dashboard.
- Nhánh dưới: ESP32 xuất tín hiệu **GPIO** điều khiển **relay**, relay đóng ngắt **quạt DC 5 V**.

Broker và Node-RED chạy trên laptop trong cùng mạng nội bộ, nên không phụ thuộc Internet hay broker công khai.

Điểm quan trọng là **ESP32 tự điều khiển relay theo nhiệt độ ngay tại chỗ**. Node-RED chỉ để giám sát.

*(Nếu đổi người:)* Phần logic điều khiển, bạn Kiệt sẽ trình bày.

**[Bấm]**

## Slide 8 – B4: Quy tắc điều khiển quạt (~1 phút)

Ở B4, nhóm em dùng điều khiển **hai ngưỡng**:

- Nhiệt độ **từ 30 °C trở lên** thì **bật quạt**.
- Nhiệt độ **từ 29 °C trở xuống** thì **tắt quạt**.
- **Ở giữa 29 và 30 °C** thì **giữ nguyên trạng thái** trước đó.

Lý do dùng hai ngưỡng mà không dùng một: nếu chỉ có một ngưỡng 30 °C thì khi nhiệt độ dao động quanh 30 °C, quạt sẽ bật tắt liên tục, vừa hại relay vừa khó chịu. Vùng trễ 1 °C giúp tránh chuyện đó.

Để kiểm tra, nhóm em dùng chuỗi thử trong bảng: **29 → 30,5 → 29,5 → 28,5 °C**, kỳ vọng quạt lần lượt **tắt → bật → bật → tắt**. Bước 29,5 °C là để kiểm tra quạt có giữ trạng thái bật hay không.

Khi mới khởi động, quạt luôn ở trạng thái tắt. Ngưỡng 30/29 °C là nhóm em đề xuất cho mô hình, sẽ chỉnh lại sau khi đo thực tế trong phòng.

**[Bấm]**

## Slide 9 – Tiêu chí nghiệm thu (~1 phút)

Để biết sản phẩm đạt hay chưa, nhóm em đặt năm tiêu chí nghiệm thu:

- **YC01:** đọc DHT22 mỗi 3 giây. Trong 60 giây phải có ít nhất **18 trên 20** cặp số đo hợp lệ.
- **YC02:** hai số đo trên dashboard, có đơn vị °C và %RH, phải **khớp với bản tin MQTT**.
- **YC03:** quạt bật, giữ, tắt đúng theo chuỗi thử vừa nói.
- **YC04:** **dừng broker** rồi bật lại. Trong lúc mất broker, quạt vẫn phải phản ứng đúng theo nhiệt độ. Khi broker chạy lại, dashboard phải nhận được trạng thái hiện tại.
- **YC05:** **rút dây tín hiệu DHT22**. Sau 3 lần đọc lỗi liên tiếp, ESP32 tắt quạt và ghi lỗi. Có số đo hợp lệ trở lại thì tiếp tục xét ngưỡng.

YC04 và YC05 là hai phần nhóm em bổ sung so với repo gốc và bài báo. Minh chứng nộp gồm log đo, bảng kết quả và video quạt chạy theo ngưỡng.

*(Nếu đổi người:)* Cuối cùng, bạn Đức Anh trình bày kế hoạch phát triển.

**[Bấm]**

## Slide 10 – Cây công việc (~45 giây)

Nhóm em chia đồ án thành **6 đầu việc lớn**, mỗi đầu việc lại chia thành việc nhỏ:

- **WP1 – Khảo sát, đặc tả:** chính là phần vừa trình bày hôm nay.
- **WP2 – Chuẩn bị:** mua linh kiện, cài Arduino IDE, Mosquitto, Node-RED, tạo repo nhóm.
- **WP3 – B3 Baseline:** sửa và nạp firmware, đi dây, import flow, gắn tag baseline.
- **WP4 – B4 Điều khiển:** lắp relay và quạt, viết logic hai ngưỡng, sửa phần kết nối lại MQTT để không chặn chương trình, xử lý lỗi cảm biến, cập nhật dashboard.
- **WP5 – Kiểm thử và mở rộng:** chạy test YC01 đến YC05, đối chiếu nhiệt ẩm kế, và nếu kịp thì làm thêm OLED, điều khiển từ xa.
- **WP6 – Báo cáo final:** viết báo cáo, làm slide, video demo và bảo vệ.

**[Bấm]**

## Slide 11 – Phân công chi tiết 1/2 (~45 giây)

*(Trên slide đang ghi TV1–TV4: TV1 = Kiệt, TV2 = Tiến Anh, TV3 = Kiên, TV4 = Đức Anh. Khi nói thì đọc tên.)*

Bảng này là phân công cho WP1 đến WP3. Mỗi việc có người làm, output cụ thể và tuần thực hiện.

- **Tuần 1:** Tiến Anh khảo sát sản phẩm. Kiệt và Kiên tìm bài báo, đọc code. Đức Anh viết đặc tả YC và làm slide.
- **Tuần 2:** Tiến Anh mua linh kiện. Kiên cài Mosquitto và Node-RED. Kiệt tạo repo nhóm và ghi lại phiên bản thư viện.
- **Tuần 3–4 là mốc B3:** Kiệt sửa và nạp firmware, output là log Serial 60 giây cho YC01. Tiến Anh đi dây và vẽ sơ đồ. Kiên import flow, tắt nhánh ThingSpeak, sửa đơn vị. Đức Anh gom minh chứng và gắn tag baseline.

Nhóm em ghi output rõ ràng để cuối mỗi tuần kiểm tra được ai đã xong việc gì.

**[Bấm]**

## Slide 12 – Phân công chi tiết 2/2 (~45 giây)

Phần tiếp theo là WP4 đến WP6.

- **Tuần 5–7 là mốc B4:** Tiến Anh lắp relay và quạt. Kiệt viết logic hai ngưỡng và phần kết nối lại MQTT, làm cùng Kiên. Đức Anh làm phần đếm lỗi cảm biến. Kiên thêm trạng thái quạt lên dashboard.
- **Tuần 8–9:** Đức Anh chạy test YC01 đến YC05. Tiến Anh đối chiếu với nhiệt ẩm kế nếu mượn được.
- **Tuần 10–12:** cả nhóm làm phần mở rộng.
- **Tuần 13–15:** báo cáo final, slide, video demo và bảo vệ.

**[Bấm]**

## Slide 13 – Tiến độ 15 tuần (~30 giây)

Đây là biểu đồ tiến độ 15 tuần. Có 5 mốc kiểm tra: **BTVN 1 ở tuần 1, baseline ở tuần 4, xong B4 ở tuần 7, xong kiểm thử ở tuần 9, và bảo vệ ở tuần 15.**

Phần tô hồng là **3 tuần cuối dành cho báo cáo final** theo yêu cầu môn học. Thanh màu xám là phần mở rộng: nhóm em chỉ làm khi YC01 đến YC05 đã đạt. Nếu bị chậm tiến độ, nhóm em sẽ bỏ phần này để không dồn việc vào 3 tuần cuối.

**[Bấm]**

## Slide 14 – Vai trò và cách làm việc nhóm (~30 giây)

Vai trò chính của từng người:
- **Kiệt:** firmware ESP32 và quản lý repo.
- **Tiến Anh:** phần cứng, đi dây, relay, quạt, nguồn.
- **Kiên:** Mosquitto và dashboard Node-RED.
- **Đức Anh:** kiểm thử và tài liệu.

Về cách làm việc: nhóm họp mỗi tuần một lần. Code đẩy lên GitHub, mỗi mốc có tag. Mỗi việc nộp sớm một ngày để người khác kiểm tra chéo. Ví dụ firmware của Kiệt do Đức Anh test theo tiêu chí YC, phần cứng của Tiến Anh do Kiệt kiểm tra trước khi cấp nguồn, dashboard của Kiên do Tiến Anh so với log MQTT.

**[Bấm]**

## Slide 15 – Cảm ơn (~15 giây)

Phần trình bày của nhóm em đến đây là hết. Em cảm ơn thầy và các bạn đã lắng nghe. Nhóm em mong nhận được góp ý của thầy để hoàn thiện bài tập lớn ạ.

---

## Chuẩn bị hỏi đáp

**1. Sao không chọn TH Elite, nó có màn hình mà?**
→ Phần lõi đo và đóng ngắt tải của TH Elite giống hệt TH Origin, chỉ thêm LCD. Làm thêm LCD thì tốn phần cứng và thời gian tích hợp. Nhóm em làm phần lõi trước, màn hình (OLED) để làm phần mở rộng.

**2. Sao không dùng luôn broker công khai như repo gốc?**
→ Broker công khai thì ai cũng đọc được topic, lại phụ thuộc Internet. Chạy Mosquitto trên laptop trong mạng nội bộ ổn định hơn khi demo trên lớp, và bài báo cũng dùng broker trong LAN.

**3. Vì sao đổi GPIO9 sang GPIO27?**
→ Trên ESP32-DevKitC, GPIO6 đến GPIO11 nối với bộ nhớ flash SPI, tài liệu Espressif khuyên không dùng. GPIO27 là chân thường, dùng tự do.

**4. Vì sao đọc 3 giây mà không phải 2 giây như repo?**
→ DHT22 chỉ đọc được tối đa 2 giây một lần (0,5 Hz). Để 3 giây cho có khoảng dư, đỡ bị đọc lỗi.

**5. Mất broker thì quạt có chạy không? Làm thế nào?**
→ Có. Logic quạt nằm trên ESP32 chứ không nằm trên Node-RED. Nhóm em sửa hàm kết nối lại: thay vì vòng `while` có `delay(5000)` chặn cả chương trình, mỗi 5 giây chỉ thử kết nối một lần (dùng `millis()`), còn vòng đọc cảm biến và điều khiển quạt vẫn chạy bình thường. Đây chính là YC04.

**6. Tại sao 3 lần lỗi mới tắt quạt, sao không tắt ngay?**
→ DHT22 thỉnh thoảng đọc lỗi một lần rồi lại bình thường. Tắt ngay thì quạt bị ngắt vô cớ. 3 lần liên tiếp, tức khoảng 9 giây, mới đủ chắc là cảm biến có vấn đề thật.

**7. Làm sao tạo được 30 °C để thử?**
→ Trước tiên thử logic bằng một chuỗi nhiệt độ giả trong code, in ra Serial. Sau đó thử trên phần cứng bằng máy sấy tóc để xa cảm biến.

**8. Relay có kích được bằng 3,3 V của ESP32 không?**
→ Nhóm em chọn module relay có ngõ vào tương thích mức 3,3 V. Nếu module không kích được thì thêm transistor để đệm.

**9. Bài báo với repo khác nhau thế nào, sao lại ghép?**
→ Cả hai dùng chung ESP32, DHT22, MQTT, Node-RED. Repo có mã nguồn để chạy được, bài báo không công bố mã nhưng có cách kiểm thử và số liệu. Repo cho phần "làm thế nào", bài báo cho phần "đánh giá thế nào".
