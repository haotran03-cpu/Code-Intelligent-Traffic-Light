# Hệ thống đèn giao thông thông minh ưu tiên xe cấp cứu

Mô hình đèn giao thông tại ngã tư, có chế độ ưu tiên cho xe cấp cứu
và giám sát, điều khiển từ xa qua ứng dụng Blynk.

## Cấu trúc

| Thư mục | Chức năng |
|---|---|
| `Uno___n_giao_thong_V2` | Arduino Uno: điều khiển đèn, hiển thị LCD 1602 I2C |
| `esp32_giam_sat` | ESP32: kết nối Wi-Fi, giao tiếp với Uno và Blynk |
| `xe_cap_cuu` | Chương trình phía xe cấp cứu |

## Thời gian các pha

| Pha | Thời gian |
|---|---|
| Xanh | 10 giây |
| Vàng | 3 giây |
| Đỏ toàn bộ | 2 giây |

## Kết nối Uno và ESP32

| ESP32 | Arduino Uno |
|---|---|
| GPIO16 (RX) | D1 (TX) |
| GPIO17 (TX) | A2 |
| GND | GND |

## Các chân ảo Blynk chính

| Chân ảo | Chức năng |
|---|---|
| V3 | Terminal |
| V4 | Ưu tiên hướng Bắc - Nam |
| V5 | Ưu tiên hướng Đông - Tây |
| V6 | Hủy ưu tiên |
| V7 | Trạng thái đang chờ |

## Cài đặt

1. Cài thư viện **Blynk** trong Arduino IDE.
2. Tạo file `esp32_giam_sat/secrets.h`:

```cpp
#pragma once
#define BLYNK_AUTH_TOKEN "token_cua_ban"
#define WIFI_SSID "ten_wifi"
#define WIFI_PASS "mat_khau"
```

3. Mở từng thư mục bằng Arduino IDE, chọn đúng board và nạp code.

## Tác giả

Trần Anh Hào, Khoa Điện tử Viễn thông, Đại học Điện Lực