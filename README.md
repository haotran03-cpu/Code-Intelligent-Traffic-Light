# Hệ thống đèn giao thông thông minh ưu tiên xe cấp cứu

Mô hình đèn giao thông tại ngã tư. Khi xe cấp cứu đến gần và phát tín hiệu RF 433 MHz, hệ thống chuyển đèn xanh cho hướng của xe theo trình tự an toàn, sau đó trở lại chu kỳ bình thường. Người vận hành có thể giám sát và điều khiển từ xa qua ứng dụng Blynk.

## Tính năng

- Chu kỳ hai pha: xanh 10 giây, vàng 3 giây, đỏ toàn phần 2 giây.
- Nhận yêu cầu ưu tiên từ ba nguồn: xe cấp cứu (RF 433 MHz), nút nhấn tại ngã tư, ứng dụng Blynk.
- Không cắt đèn đột ngột: hướng xung đột được giữ xanh tối thiểu 4 giây, rồi qua vàng và đỏ toàn phần.
- Gói tin RF có ID xe và checksum để loại nhiễu và mã không hợp lệ.
- LCD 16x2 hiển thị màu đèn hai hướng và thời gian còn lại.
- Blynk hiển thị trạng thái, đếm ngược, nhật ký và gửi sự kiện khi có yêu cầu ưu tiên.

## Kiến trúc

```mermaid
flowchart LR
    A[Xe cấp cứu<br/>Arduino Nano + FS1000A] -- RF 433 MHz --> B[Ngã tư<br/>Arduino Uno]
    B -- UART 9600 --> C[ESP32]
    C -- Lệnh N / E / X --> B
    C <-- Wi-Fi --> D[Ứng dụng Blynk]
    B --> E[Đèn hai hướng + LCD]
```

| Thư mục | Board | Chức năng |
|---|---|---|
| `Uno___n_giao_thong_V2` | Arduino Uno | Điều khiển đèn, xử lý ưu tiên, hiển thị LCD |
| `esp32_giam_sat` | ESP32 | Cầu nối giữa Uno và Blynk |
| `xe_cap_cuu` | Arduino Nano | Phát tín hiệu ưu tiên từ xe |

## Sơ đồ nối chân

### Arduino Uno (ngã tư)

| Chân | Kết nối |
|---|---|
| D4, D5, D6 | Đèn đỏ, vàng, xanh hướng Bắc - Nam |
| D7, D8, A0 | Đèn đỏ, vàng, xanh hướng Đông - Tây |
| D2 | DATA của module thu RF 433 MHz |
| D3 | Nút ưu tiên Bắc - Nam (nối GND khi nhấn) |
| A3 | Nút ưu tiên Đông - Tây (nối GND khi nhấn) |
| A4, A5 | SDA, SCL của LCD I2C |
| D1 (TX) | ESP32 GPIO16, qua cầu phân áp |
| A2 | ESP32 GPIO17 |

### Uno và ESP32

D1 của Uno xuất mức 5 V nên phải hạ xuống 3,3 V trước khi vào ESP32. GND của hai board nối chung.

```text
Uno D1 ---[1k]---+---> ESP32 GPIO16
                 |
                [2k]   (hai điện trở 1k nối tiếp)
                 |
                GND

ESP32 GPIO17 --------> Uno A2
```

### Arduino Nano (xe cấp cứu)

| Chân | Kết nối |
|---|---|
| D10 | DATA của FS1000A |
| VIN | Pin 9 V (qua công tắc) và VCC của FS1000A |
| D2 | Nút ưu tiên Bắc - Nam (nối GND khi nhấn) |
| D3 | Nút ưu tiên Đông - Tây (nối GND khi nhấn) |
| D13 | LED có sẵn trên board, sáng khi đang phát |

Anten của FS1000A là dây đồng dài 17,3 cm.

## Cách hoạt động của chế độ ưu tiên

1. Nhấn nút trên xe, Nano phát mã trong 8 giây, mỗi gói cách nhau 300 ms.
2. Uno kiểm tra checksum và ID xe (hợp lệ: `0x01`, `0x02`).
3. Nếu hướng của xe đang xanh, đèn xanh được giữ lại. Nếu không, Uno cho hướng kia qua vàng và đỏ toàn phần rồi mới bật xanh ưu tiên.
4. Ưu tiên kết thúc khi mất tín hiệu 5 giây, khi có lệnh hủy từ ứng dụng, hoặc khi xanh ưu tiên đủ 20 giây.
5. Hệ thống qua vàng, đỏ toàn phần rồi trả đèn xanh cho hướng đã chờ.

Ưu tiên bật từ ứng dụng không tự hết sau 5 giây, mà giữ đến khi hủy hoặc đủ 20 giây. Xe vừa được ưu tiên sẽ bị bỏ qua 15 giây nếu yêu cầu lại cùng hướng. Khi đang ưu tiên một hướng, yêu cầu từ hướng còn lại không được nhận.

## Giao thức

**Gói tin RF (24 bit):** `[ID xe][hướng][checksum]`, với hướng 0 là Bắc - Nam, 1 là Đông - Tây và `checksum = ID ^ hướng ^ 0xAA`. Ví dụ xe `0x01` hướng Bắc - Nam: `0x0100AB`.

**UART giữa Uno và ESP32 (9600 baud):**

| Chiều | Bản tin | Ý nghĩa |
|---|---|---|
| Uno đến ESP32 | `#S,<trạng thái>` | Đổi trạng thái đèn |
| Uno đến ESP32 | `#E,<hướng>,<id>` | Bắt đầu yêu cầu ưu tiên (id 0 là thủ công) |
| Uno đến ESP32 | `#X` | Kết thúc ưu tiên |
| ESP32 đến Uno | `N`, `E`, `X` | Ưu tiên Bắc - Nam, ưu tiên Đông - Tây, hủy |

## Cấu hình Blynk

| Chân ảo | Chức năng |
|---|---|
| V0 | LED xanh Bắc - Nam (0 hoặc 255) |
| V1 | LED xanh Đông - Tây (0 hoặc 255) |
| V2 | Đếm ngược (giây) |
| V3 | Terminal nhật ký |
| V4 | Nút ưu tiên Bắc - Nam |
| V5 | Nút ưu tiên Đông - Tây |
| V6 | Nút hủy ưu tiên |
| V7 | Trạng thái dạng chữ |

Tạo thêm event có mã `xe_cap_cuu` nếu muốn nhận thông báo. Nếu dùng tài khoản Blynk khác, thay `BLYNK_TEMPLATE_ID` và `BLYNK_TEMPLATE_NAME` trong `esp32_giam_sat.ino`.

## Cài đặt

1. Trong Arduino IDE, cài gói board **esp32** và các thư viện **rc-switch**, **LiquidCrystal_I2C**, **Blynk**.
2. Tạo file `esp32_giam_sat/secrets.h`. File này không được đưa lên GitHub:

   ```cpp
   #pragma once
   #define BLYNK_AUTH_TOKEN "token_cua_ban"
   #define WIFI_SSID "ten_wifi"
   #define WIFI_PASS "mat_khau"
   ```

3. Mở từng thư mục, chọn đúng board và nạp code.
4. Xem nhật ký bằng Serial Monitor: Uno 9600 baud, ESP32 và Nano 115200 baud.

Nếu LCD không hiện chữ, thử đổi địa chỉ I2C từ `0x27` sang `0x3F` trong code Uno.

## Tác giả

Trần Anh Hào, Khoa Điện tử Viễn thông, Đại học Điện Lực