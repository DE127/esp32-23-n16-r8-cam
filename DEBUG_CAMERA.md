# 🔧 Debug Camera Issues - Hướng dẫn khắc phục lỗi

## ❌ Lỗi: "Failed to fetch" khi chụp ảnh

### Nguyên nhân có thể:
1. Camera chưa khởi tạo đúng
2. Kết nối WiFi không ổn định
3. Camera hardware bị lỗi
4. Thiếu PSRAM hoặc PSRAM lỗi
5. Pin cấp nguồn không đủ

### Các bước kiểm tra:

#### 1. Kiểm tra Serial Monitor
```bash
# Windows PowerShell
idf.py monitor

# Xem log để tìm lỗi:
# - "Camera Init Failed" → Lỗi khởi tạo
# - "Camera capture failed" → Lỗi chụp ảnh
# - "JPEG compression failed" → Lỗi nén ảnh
```

#### 2. Kiểm tra phần cứng
- ✅ Đảm bảo camera module được cắm chặt
- ✅ Kiểm tra dây nguồn camera (3.3V)
- ✅ Kiểm tra các pin kết nối camera
- ✅ Đảm bảo nguồn cấp đủ mạnh (>=2A USB-C)

#### 3. Kiểm tra PSRAM
```bash
# Trong log sẽ thấy:
# "PSRAM initialized" → OK
# "PSRAM not found" → LỖI - cần enable PSRAM
```

#### 4. Test camera đơn giản
Thêm code test vào `app_main()`:
```c
// Chụp thử 1 ảnh
camera_fb_t *fb = esp_camera_fb_get();
if (fb) {
    ESP_LOGI(TAG, "Test OK: %d bytes", fb->len);
    esp_camera_fb_return(fb);
} else {
    ESP_LOGE(TAG, "Test FAILED!");
}
```

#### 5. Giảm độ phân giải
Nếu vẫn lỗi, thử giảm trong `init_camera()`:
```c
config.frame_size = FRAMESIZE_QVGA;  // 320x240 (nhỏ hơn)
config.jpeg_quality = 15;  // Chất lượng thấp hơn
```

#### 6. Kiểm tra WiFi
```bash
# Ping từ máy tính:
ping 192.168.4.1

# Nếu không ping được:
# - Kiểm tra kết nối WiFi "ESP32-CAM-S3"
# - Tắt firewall
# - Thử trình duyệt khác
```

#### 7. Tăng timeout HTTP Server
Sửa trong `start_webserver()`:
```c
config.stack_size = 16384;  // Tăng từ 8192
config.recv_wait_timeout = 10;  // Thêm timeout
config.send_wait_timeout = 10;
```

## 🌡️ Các tips giảm nhiệt thêm:

1. **Giảm clock CPU:**
```c
// Thêm vào app_main()
esp_pm_config_esp32s3_t pm_config = {
    .max_freq_mhz = 160,  // Giảm từ 240MHz
    .min_freq_mhz = 80,
    .light_sleep_enable = true
};
esp_pm_configure(&pm_config);
```

2. **Tắt các peripheral không dùng:**
```c
// Tắt Bluetooth nếu không dùng
// Trong menuconfig: Component config → Bluetooth → [disable]
```

3. **Thêm delay giữa các lần chụp:**
```javascript
// Trong HTML
let lastCapture = 0;
function capturePhoto() {
    const now = Date.now();
    if (now - lastCapture < 1000) {  // Min 1s giữa các lần
        alert('Vui long cho 1 giay');
        return;
    }
    lastCapture = now;
    // ... code chụp ảnh
}
```

## 📋 Checklist trước khi flash:

- [ ] Đã cấu hình đúng PSRAM trong menuconfig
- [ ] Đã chọn đúng board ESP32-S3
- [ ] Đã enable camera support
- [ ] Nguồn cấp >= 2A
- [ ] Camera module được cắm chặt
- [ ] Đã test với code đơn giản trước

## 🔍 Xem log chi tiết:

```bash
# Build với debug level cao
idf.py menuconfig
# → Component config → Log output → Default log verbosity → Debug

idf.py build flash monitor
```

## 📞 Nếu vẫn lỗi:

1. Kiểm tra lại tất cả các pin theo pinout
2. Thử ví dụ mẫu của ESP-IDF: `examples/camera/camera_web_server`
3. Test camera với Arduino IDE để xác định hardware OK
4. Kiểm tra camera module có bị hỏng không (test với board khác)

## ✅ Khi nào camera hoạt động tốt:

- Log hiện: "Camera initialized successfully"
- Log hiện: "Test capture successful"
- Web server start OK
- Có thể ping được 192.168.4.1
- Chụp ảnh thành công ngay lần đầu
- File ảnh có kích thước hợp lý (30-200KB)
