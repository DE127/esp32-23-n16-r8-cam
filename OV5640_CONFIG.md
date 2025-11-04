# 📷 OV5640 Camera Configuration - ESP32-S3

## 🎯 Thông số OV5640

### Đặc điểm:
- **Độ phân giải**: 5 Megapixel (2592 x 1944)
- **Sensor**: 1/4" CMOS
- **Frame rate**: 15fps @ 5MP, 30fps @ 1080p
- **Interface**: DVP/MIPI (dùng DVP với ESP32-S3)
- **Auto Focus**: Có (AF motor driver built-in)
- **Flash LED**: Hỗ trợ

## ⚙️ Cấu hình đã áp dụng

### Resolution Settings:
```c
config.frame_size = FRAMESIZE_UXGA;  // 1600x1200
config.jpeg_quality = 8;              // High quality (4-8)
config.fb_count = 2;                  // 2 buffers
config.xclk_freq_hz = 20000000;      // 20MHz optimal
```

### Các độ phân giải có sẵn cho OV5640:

| Mode | Resolution | Aspect | File Size | Use Case |
|------|-----------|--------|-----------|----------|
| **QSXGA** | 2560x1920 | 4:3 | 500-800KB | Maximum quality |
| **QXGA** | 2048x1536 | 4:3 | 400-600KB | High resolution |
| **UXGA** | 1600x1200 | 4:3 | 200-400KB | **Default** - Best balance |
| **SXGA** | 1280x1024 | 5:4 | 150-300KB | Good quality, faster |
| **HD** | 1280x720 | 16:9 | 100-250KB | 720p video |
| **XGA** | 1024x768 | 4:3 | 80-150KB | Standard |
| **SVGA** | 800x600 | 4:3 | 50-100KB | Small file |
| **VGA** | 640x480 | 4:3 | 30-70KB | Preview |
| **QVGA** | 320x240 | 4:3 | 10-25KB | Thumbnail |

### Sensor Features:
```c
// Auto Exposure Control
s->set_exposure_ctrl(s, 1);    // Enable AEC
s->set_aec2(s, 1);             // Enable AEC DSP
s->set_ae_level(s, 0);         // -2 to 2
s->set_aec_value(s, 300);      // Manual value

// Auto Gain Control
s->set_gain_ctrl(s, 1);        // Enable AGC
s->set_gainceiling(s, 6);      // Max gain for low light

// Auto White Balance
s->set_whitebal(s, 1);         // Enable AWB
s->set_awb_gain(s, 1);         // AWB gain
s->set_wb_mode(s, 0);          // 0=Auto, 1=Sunny, 2=Cloudy

// Image Enhancement
s->set_contrast(s, 1);         // +1 for OV5640
s->set_sharpness(s, 0);        // Auto sharpness
s->set_denoise(s, 0);          // Noise reduction
s->set_bpc(s, 1);              // Bad pixel correction
s->set_wpc(s, 1);              // White pixel correction
s->set_lenc(s, 1);             // Lens correction
```

## 🔄 Thay đổi độ phân giải

### Trong code (file hello_world_main.c):

```c
// Line ~220: Thay đổi frame_size
config.frame_size = FRAMESIZE_HD;     // 1280x720 cho 720p
// hoặc
config.frame_size = FRAMESIZE_QXGA;   // 2048x1536 cho max quality
// hoặc
config.frame_size = FRAMESIZE_VGA;    // 640x480 cho nhẹ

// Điều chỉnh JPEG quality tương ứng:
config.jpeg_quality = 6;   // Cho high resolution (4-8)
config.jpeg_quality = 10;  // Cho medium resolution (8-12)
config.jpeg_quality = 15;  // Cho low resolution (12-20)
```

## 🌡️ Giảm nhiệt cho OV5640

### 1. Giảm độ phân giải:
```c
config.frame_size = FRAMESIZE_HD;   // 1280x720 thay vì UXGA
```

### 2. Giảm quality:
```c
config.jpeg_quality = 12;  // Thay vì 8
```

### 3. Giảm clock:
```c
config.xclk_freq_hz = 16000000;  // 16MHz thay vì 20MHz
```

### 4. Sử dụng 1 buffer:
```c
config.fb_count = 1;  // Thay vì 2
```

## 📊 So sánh hiệu năng

### UXGA (1600x1200) - Hiện tại:
- ✅ Độ phân giải tốt
- ✅ File size vừa phải (~200-400KB)
- ⚠️ Nhiệt độ trung bình
- ✅ Tốc độ ổn định

### HD (1280x720):
- ✅ Nhiệt độ thấp hơn
- ✅ File nhỏ hơn (~100-250KB)
- ✅ Capture nhanh hơn
- ⚠️ Độ chi tiết thấp hơn

### QXGA (2048x1536):
- ✅ Chi tiết cao nhất
- ⚠️ File lớn (~400-600KB)
- ⚠️ Nhiệt độ cao
- ⚠️ Capture chậm hơn

## 🎨 Điều chỉnh hình ảnh

### Trong code, tìm đến sensor settings:

```c
// Độ sáng (-2 to 2)
s->set_brightness(s, 0);    // 0=normal, +2=brighter

// Độ tương phản (-2 to 2)
s->set_contrast(s, 1);      // +1 cho OV5640

// Độ bão hòa màu (-2 to 2)
s->set_saturation(s, 0);    // 0=normal

// Lật ảnh
s->set_hmirror(s, 1);       // 1=mirror horizontal
s->set_vflip(s, 1);         // 1=flip vertical

// White Balance Mode
s->set_wb_mode(s, 0);       // 0=Auto, 1=Sunny, 2=Cloudy
                            // 3=Office, 4=Home
```

## 🐛 Troubleshooting OV5640

### Camera không khởi tạo:
```
E (xxx) ESP32-CAM: Camera Init Failed: 0x105
```
**Giải pháp:**
1. Kiểm tra nguồn cấp (cần >=2A)
2. Kiểm tra kết nối I2C (SDA/SCL)
3. Kiểm tra PSRAM enabled
4. Reset ESP32

### Ảnh bị tối:
```c
s->set_brightness(s, 1);       // Tăng độ sáng
s->set_ae_level(s, 1);         // Tăng exposure
s->set_gainceiling(s, 6);      // Max gain
```

### Ảnh bị mờ:
```c
s->set_sharpness(s, 2);        // Tăng độ sắc nét
s->set_denoise(s, 0);          // Tắt denoise
```

### Ảnh bị nhiễu:
```c
s->set_denoise(s, 3);          // Bật noise reduction
s->set_bpc(s, 1);              // Bad pixel correction
s->set_wpc(s, 1);              // White pixel correction
```

### Màu sắc không đúng:
```c
s->set_wb_mode(s, 1);          // Thử Sunny mode
s->set_saturation(s, 1);       // Tăng saturation
```

## 💡 Tips sử dụng OV5640

1. **Auto Focus**: OV5640 có AF, cần delay ~500ms sau init
2. **Low Light**: OV5640 tốt trong điều kiện ánh sáng yếu nhờ gainceiling=6
3. **Outdoor**: Dùng wb_mode=1 (Sunny) cho ảnh ngoài trời
4. **Indoor**: Dùng wb_mode=3 (Office) cho văn phòng
5. **Night**: Tăng ae_level và gainceiling

## 📈 Tối ưu hiệu suất

### Cho chất lượng cao:
```c
config.frame_size = FRAMESIZE_QXGA;
config.jpeg_quality = 6;
config.fb_count = 2;
```

### Cho tốc độ nhanh:
```c
config.frame_size = FRAMESIZE_HD;
config.jpeg_quality = 12;
config.fb_count = 1;
```

### Cho cân bằng (recommended):
```c
config.frame_size = FRAMESIZE_UXGA;  // 1600x1200
config.jpeg_quality = 8;
config.fb_count = 2;
```

## 🔗 Tài liệu tham khảo

- OV5640 Datasheet: https://cdn.sparkfun.com/datasheets/Sensors/LightImaging/OV5640_datasheet.pdf
- ESP32 Camera Driver: https://github.com/espressif/esp32-camera
