# ESP32-S3-N16R8 Camera WiFi Streaming

Chương trình camera streaming qua WiFi với giao diện web điều khiển đèn LED flash.

## 🎯 Tính năng

- ✅ Phát WiFi Access Point (không cần router)
- ✅ Stream camera real-time qua web
- ✅ Giao diện web đẹp, responsive (PC & mobile)
- ✅ Điều khiển đèn Flash LED
- ✅ Độ phân giải VGA (640x480)
- ✅ JPEG streaming với chất lượng cao

## 📋 Yêu cầu

- ESP32-S3-N16R8 với camera module
- ESP-IDF v5.0 trở lên
- USB cable để flash

## 🔌 Kết nối Camera

Camera pins được cấu hình như sau (dựa trên pinout):

| Camera Pin | ESP32-S3 GPIO |
|------------|---------------|
| D0         | GPIO11        |
| D1         | GPIO9         |
| D2         | GPIO8         |
| D3         | GPIO10        |
| D4         | GPIO12        |
| D5         | GPIO18        |
| D6         | GPIO17        |
| D7         | GPIO16        |
| XCLK       | GPIO15        |
| PCLK       | GPIO13        |
| VSYNC      | GPIO6         |
| HREF       | GPIO7         |
| SDA        | GPIO4         |
| SCL        | GPIO5         |
| LED Flash  | GPIO48        |

**Lưu ý:** Nếu module của bạn có pinout khác, chỉnh sửa trong file `main/hello_world_main.c`

## 🚀 Cách sử dụng

### 1. Cài đặt ESP-IDF

```powershell
# Nếu chưa cài, tải ESP-IDF từ:
# https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/
```

### 2. Set target cho ESP32-S3

```powershell
idf.py set-target esp32s3
```

### 3. Cấu hình (Optional)

Mở menuconfig để tùy chỉnh:

```powershell
idf.py menuconfig
```

Các cấu hình quan trọng:
- Component config → ESP32S3-Specific → Support for external PSRAM (Enable)
- Component config → Camera configuration
- Component config → Wi-Fi → WiFi AMPDU TX/RX

### 4. Build project

```powershell
idf.py build
```

### 5. Flash vào ESP32

```powershell
idf.py -p COM7 flash monitor
```

Thay `COM3` bằng port của bạn (có thể là COM4, COM5, etc.)

### 6. Kết nối và sử dụng

1. **Kết nối WiFi:**
   - SSID: `ESP32-CAM-S3`
   - Password: `12345678`

2. **Mở trình duyệt:**
   - Vào địa chỉ: `http://192.168.4.1`

3. **Sử dụng:**
   - Xem live stream từ camera
   - Nhấn nút "💡 Bật Đèn Flash" để bật/tắt đèn
   - Nhấn "🔄 Làm Mới" để reload trang

## 🎨 Tùy chỉnh

### Thay đổi WiFi SSID/Password

Mở `main/hello_world_main.c` và chỉnh sửa:

```c
#define WIFI_SSID      "TenWiFiCuaBan"
#define WIFI_PASS      "MatKhauCuaBan"
```

### Thay đổi độ phân giải camera

Trong hàm `init_camera()`:

```c
config.frame_size = FRAMESIZE_VGA;  // Thay đổi thành:
// FRAMESIZE_QVGA (320x240) - nhanh hơn
// FRAMESIZE_SVGA (800x600) - chi tiết hơn
// FRAMESIZE_HD (1280x720) - HD
// FRAMESIZE_UXGA (1600x1200) - Full HD
```

### Thay đổi chất lượng JPEG

```c
config.jpeg_quality = 12;  // 10-63, số nhỏ hơn = chất lượng cao hơn
```

### Thay đổi GPIO LED

```c
#define LED_GPIO       GPIO_NUM_48  // Thay số 48 bằng GPIO khác
```

## 🐛 Xử lý lỗi

### Camera Init Failed

- Kiểm tra kết nối camera module
- Kiểm tra GPIO pins có đúng không
- Thử reset module (nhấn nút RST)

### WiFi không kết nối được

- Đảm bảo password đúng (tối thiểu 8 ký tự)
- Thử xóa WiFi cũ và kết nối lại
- Check xem ESP32 có khởi động thành công không (monitor log)

### Stream lag/chậm

- Giảm frame size xuống QVGA
- Tăng `jpeg_quality` (số lớn hơn)
- Đứng gần ESP32 hơn (tín hiệu WiFi mạnh hơn)

### Out of Memory

- Enable PSRAM trong menuconfig
- Giảm frame size
- Giảm số buffer: `config.fb_count = 1`

## 📱 Sử dụng trên điện thoại

1. Vào Settings → WiFi
2. Kết nối: ESP32-CAM-S3 (password: 12345678)
3. Mở trình duyệt (Chrome, Safari, etc.)
4. Truy cập: http://192.168.4.1
5. Giao diện tự động responsive cho mobile

## 🔧 Nâng cao

### Thêm authentication

Thêm vào web server để bảo mật:

```c
// Trong index_handler, kiểm tra header Authorization
```

### Lưu ảnh

Thêm nút "Chụp ảnh" và lưu vào SD card hoặc gửi qua HTTP POST

### Thêm điều khiển servo/motor

Tương tự LED handler, tạo endpoint `/motor?angle=90`

### Multiple cameras

ESP32-S3 có thể hỗ trợ 2 cameras với các GPIO khác nhau

## 📊 Hiệu năng

- FPS: ~15-25 fps (VGA)
- Latency: ~200-300ms
- WiFi Range: 10-30m (tùy môi trường)
- Power: ~500mA khi streaming + LED

## 📝 License

Free to use cho mục đích học tập và thương mại.

## 💡 Tips

- Sử dụng nguồn 5V/2A ổn định
- Thêm tụ lọc nếu nguồn không ổn
- Đặt ESP32 ở nơi thoáng khí (chip nóng khi stream lâu)
- LED flash tốn nhiều điện, tắt khi không dùng

## 🆘 Hỗ trợ

Nếu gặp vấn đề:
1. Check log serial monitor: `idf.py monitor`
2. Check ESP-IDF version: `idf.py --version`
3. Google error message
4. ESP32 forum: https://esp32.com/

---

**Chúc bạn thành công! 🎉**
