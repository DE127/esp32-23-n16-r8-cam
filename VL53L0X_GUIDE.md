# 📏 VL53L0X Distance Sensor Guide

## 🔌 Hardware Setup

### Kết Nối VL53L0X với ESP32-S3

```
VL53L0X Module          ESP32-S3
──────────────          ────────
VCC         ────────>   3.3V
GND         ────────>   GND
SCL         ────────>   GPIO9
SDA         ────────>   GPIO8
XSHUT       ────────>   GPIO14 (Enable/Shutdown control)
```

**Lưu ý:**
- ⚠️ VL53L0X chỉ hoạt động với **3.3V**, KHÔNG dùng 5V!
- GPIO9, GPIO8 khác với I2C của camera (GPIO5, GPIO4)
- Dùng I2C port riêng (I2C_NUM_1) để tránh xung đột
- **XSHUT (GPIO14)**: HIGH = Enable, LOW = Shutdown
  - Khi XSHUT = LOW → VL53L0X tắt hoàn toàn, tiết kiệm pin
  - Khi XSHUT = HIGH → VL53L0X hoạt động bình thường
  - Có thể bỏ qua nếu muốn luôn bật (nối XSHUT vào VCC)

## 🎯 Thông Số Kỹ Thuật

| Thông Số | Giá Trị |
|----------|---------|
| **Cảm biến** | Time-of-Flight (ToF) Laser |
| **Khoảng đo** | 30mm - 2000mm (3cm - 2m) |
| **Độ chính xác** | ±3% (±30mm @ 1m) |
| **Tốc độ đo** | ~200ms/lần (High Accuracy Mode) |
| **Góc phát xạ** | ~25° (cone) |
| **I2C Address** | 0x29 (default) |
| **Điện áp** | 3.3V |
| **Dòng tiêu thụ** | ~19mA (đo liên tục) |

## 🚀 Chức Năng Đã Thêm

### 1. **Đo Khoảng Cách 10 Lần**
```c
// Đo 10 lần, mỗi lần cách nhau 50ms
// Tính trung bình các lần đo hợp lệ
// Hiển thị: Average, Min, Max, Delta
```

**Lợi ích:**
- ✅ Loại bỏ nhiễu và outliers
- ✅ Kết quả ổn định hơn
- ✅ Độ tin cậy cao

### 2. **HTTP API Endpoint**
```
GET http://192.168.4.1/distance
```

**Response:**
```
✅ Khoang cach: 456 mm (45.6 cm)
Do 10/10 lan thanh cong
Min: 454 mm | Max: 459 mm | Delta: 5 mm
```

### 3. **Giao Diện Web**
- Nút **📏 Do Khoang Cach** màu tím gradient
- Hiển thị kết quả realtime với màu sắc:
  - 🟢 Xanh: Đo thành công
  - 🔴 Đỏ: Lỗi hoặc không đo được
- Hiển thị thời gian đo (~2 giây cho 10 lần)

## 📊 Cách Sử Dụng

### Trên Web Interface:

1. **Mở trình duyệt**: http://192.168.4.1
2. **Nhấn nút**: 📏 Do Khoang Cach
3. **Đợi ~2 giây**: Đang đo 10 lần
4. **Xem kết quả**: Hiển thị khoảng cách trung bình

### Qua Serial Monitor:

```
I (12345) ESP32-CAM: Distance measurement triggered by user
I (12456) ESP32-CAM: Measurement 1: 456 mm
I (12567) ESP32-CAM: Measurement 2: 455 mm
I (12678) ESP32-CAM: Measurement 3: 457 mm
...
I (13456) ESP32-CAM: Average distance: 456 mm (from 10 measurements)
```

## 🔧 Configuration Options

### 1. **Timing Budget (Độ Chính Xác vs Tốc Độ)**

Hiện tại: **200ms** (High Accuracy)

```c
// Trong init_vl53l0x():
VL53L0X_SetMeasurementTimingBudgetMicroSeconds(&vl53l0x_dev, 200000);
```

**Các lựa chọn:**
| Timing Budget | Độ Chính Xác | Tốc Độ | Use Case |
|---------------|--------------|--------|----------|
| 20ms | ±5% | Rất nhanh | Tracking nhanh |
| 33ms | ±4% | Nhanh | Robotics |
| **200ms** | **±3%** | **Trung bình** | **General** ✅ |
| 500ms | ±2% | Chậm | Precision |

### 2. **Số Lần Đo**

Hiện tại: **10 lần**

```c
// Trong distance_handler():
const int num_measurements = 10;
```

**Điều chỉnh:**
- 5 lần: Nhanh hơn (~1s)
- 10 lần: Cân bằng (~2s) ✅
- 20 lần: Chính xác hơn (~4s)

### 3. **XSHUT Control (Power Management)**

Hiện tại: **Luôn bật** (GPIO14 = HIGH)

**Enable VL53L0X:**
```c
gpio_set_level(VL53L0X_XSHUT_GPIO, 1);  // Bật
vTaskDelay(pdMS_TO_TICKS(50));          // Đợi boot
```

**Shutdown VL53L0X (Tiết kiệm pin):**
```c
gpio_set_level(VL53L0X_XSHUT_GPIO, 0);  // Tắt
// VL53L0X tiêu thụ ~0mA khi XSHUT = LOW
```

**Use Cases:**
- **Battery powered**: Tắt VL53L0X khi không dùng
- **Multiple sensors**: Dùng XSHUT để chọn sensor (I2C address conflict)
- **Power saving**: Shutdown khi ESP32 deep sleep

**Ví dụ - Chỉ bật khi đo:**
```c
// Trong distance_handler():
gpio_set_level(VL53L0X_XSHUT_GPIO, 1);  // Enable
vTaskDelay(pdMS_TO_TICKS(50));          // Boot time
// ... đo khoảng cách ...
gpio_set_level(VL53L0X_XSHUT_GPIO, 0);  // Shutdown
```

### 4. **Range Profile**

```c
// Thêm vào init_vl53l0x() nếu cần:

// Long Range (đến 2m, chậm hơn):
VL53L0X_SetLimitCheckEnable(&vl53l0x_dev, 
    VL53L0X_CHECKENABLE_SIGNAL_RATE_FINAL_RANGE, 1);
VL53L0X_SetLimitCheckValue(&vl53l0x_dev, 
    VL53L0X_CHECKENABLE_SIGNAL_RATE_FINAL_RANGE, 
    (FixPoint1616_t)(0.1*65536));

// High Speed (nhanh hơn, ngắn hơn ~1.2m):
VL53L0X_SetLimitCheckValue(&vl53l0x_dev, 
    VL53L0X_CHECKENABLE_SIGNAL_RATE_FINAL_RANGE, 
    (FixPoint1616_t)(0.25*65536));
```

## 🐛 Troubleshooting

### Lỗi: "VL53L0X DataInit failed"

**Nguyên nhân:**
- Module chưa được cấp nguồn đúng
- I2C wiring sai
- Địa chỉ I2C conflict

**Giải pháp:**
1. Kiểm tra VCC = 3.3V (không phải 5V!)
2. Kiểm tra GND kết nối
3. Kiểm tra SCL/SDA không bị đảo
4. Thử scan I2C:
```c
// Thêm vào app_main() để debug:
for (int i = 0; i < 128; i++) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i << 1) | I2C_MASTER_WRITE, true);
    i2c_master_stop(cmd);
    if (i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, 50/portTICK_PERIOD_MS) == ESP_OK) {
        ESP_LOGI(TAG, "Found device at 0x%02X", i);
    }
    i2c_cmd_link_delete(cmd);
}
// Phải thấy: "Found device at 0x29"
```

### Lỗi: "Khong do duoc khoang cach"

**Nguyên nhân:**
- Vật thể quá xa (> 2m)
- Vật thể quá gần (< 30mm)
- Bề mặt phản xạ kém (đen, mờ, thấm ánh sáng)
- Ánh sáng mặt trời mạnh gây nhiễu

**Giải pháp:**
1. Đảm bảo khoảng cách 5cm - 1.5m
2. Đo vật có bề mặt trắng/sáng màu
3. Tránh ánh sáng mặt trời trực tiếp
4. Đặt module vuông góc với bề mặt đo

### Lỗi: "All distance measurements failed"

**Nguyên nhân:**
- Module bị lỗi firmware
- Timing budget không phù hợp
- Nhiễu I2C

**Giải pháp:**
1. Reset module (ngắt nguồn 5s)
2. Giảm timing budget xuống 33ms
3. Thêm pull-up resistor (4.7kΩ) cho SDA/SCL
4. Kiểm tra dây I2C không quá dài (< 20cm tốt nhất)

### Kết Quả Không Ổn Định (Delta > 50mm)

**Giải pháp:**
1. Tăng số lần đo lên 20
2. Tăng timing budget lên 500ms
3. Cố định module (không rung)
4. Loại bỏ outliers:
```c
// Thêm vào distance_handler():
// Loại bỏ min và max trước khi tính trung bình
uint16_t sorted[num_measurements];
memcpy(sorted, distances, valid_count * sizeof(uint16_t));
// ... sort and remove outliers ...
```

## 📐 Use Cases

### 1. **Auto Focus Assist**
```
Đo khoảng cách → Cài AF distance → Chụp ảnh
```

**Code:**
```c
// Trong autofocus_handler():
// Đọc khoảng cách trước
uint16_t distance_mm = measure_distance_once();
// Set AF zone dựa trên distance
if (distance_mm < 500) {
    // Close focus
} else if (distance_mm < 1000) {
    // Mid focus
} else {
    // Far focus
}
```

### 2. **Object Detection**
```
Phát hiện vật thể xuất hiện trong khoảng < 30cm
→ Tự động chụp ảnh
```

### 3. **Parking Assist**
```
Hiển thị khoảng cách realtime khi lùi xe
< 20cm: Đỏ, STOP!
20-50cm: Vàng, Cẩn thận
> 50cm: Xanh, An toàn
```

### 4. **Inventory Scanner**
```
Đo kích thước hộp:
- Chiều dài: Di chuyển VL53L0X theo chiều dọc
- Chiều rộng: Di chuyển theo chiều ngang
- Chiều cao: Đo từ trên xuống
```

## 🎨 Customization

### Thay Đổi Số Lần Đo

```c
// File: hello_world_main.c, dòng ~678
const int num_measurements = 20;  // Thay 10 → 20
```

### Thêm Timeout Cho Mỗi Lần Đo

```c
// Trong distance_handler(), thay:
VL53L0X_Error status = VL53L0X_PerformSingleRangingMeasurement(&vl53l0x_dev, &measurement);

// Bằng:
int timeout = 0;
while (timeout < 10) {  // 10 x 20ms = 200ms timeout
    status = VL53L0X_GetRangingMeasurementData(&vl53l0x_dev, &measurement);
    if (status == VL53L0X_ERROR_NONE) break;
    vTaskDelay(pdMS_TO_TICKS(20));
    timeout++;
}
```

### Thêm Filter (Moving Average)

```c
#define FILTER_SIZE 5
static uint16_t filter_buffer[FILTER_SIZE] = {0};
static int filter_index = 0;

uint16_t filtered_distance(uint16_t new_distance) {
    filter_buffer[filter_index] = new_distance;
    filter_index = (filter_index + 1) % FILTER_SIZE;
    
    uint32_t sum = 0;
    for (int i = 0; i < FILTER_SIZE; i++) {
        sum += filter_buffer[i];
    }
    return sum / FILTER_SIZE;
}
```

## 🔗 API Reference

### HTTP Endpoints

| Endpoint | Method | Description | Response Time |
|----------|--------|-------------|---------------|
| `/distance` | GET | Đo khoảng cách 10 lần | ~2s |

### Response Format

**Success:**
```
✅ Khoang cach: {avg} mm ({avg/10} cm)
Do {valid}/{total} lan thanh cong
Min: {min} mm | Max: {max} mm | Delta: {delta} mm
```

**Error:**
```
❌ Khong do duoc khoang cach! Kiem tra module VL53L0X.
```

## 🚀 Build & Flash

```powershell
cd "C:\Users\Asus Vivobook\esp32-23-n16-r8-cam"
idf.py build flash monitor
```

**Kỳ vọng output:**
```
I (1234) ESP32-CAM: Initializing I2C and VL53L0X distance sensor...
I (1245) ESP32-CAM: I2C initialized on SDA=8, SCL=9
I (1356) ESP32-CAM: VL53L0X initialized successfully (High Accuracy Mode, 200ms)
I (1357) ESP32-CAM: ✅ VL53L0X ready! Distance range: 30mm - 2000mm
```

## 📊 Performance

| Metric | Value |
|--------|-------|
| Init Time | ~120ms |
| Single Measurement | ~200ms |
| 10 Measurements | ~2s |
| Accuracy @ 50cm | ±2mm |
| Accuracy @ 1m | ±30mm |
| Max Range (white surface) | ~2000mm |
| Max Range (black surface) | ~600mm |

## 🎯 Tips

1. **Bề mặt sáng màu đo xa hơn** (2m vs 60cm với đen)
2. **Đặt vuông góc** để độ chính xác cao nhất
3. **Tránh ánh sáng mặt trời** (IR gây nhiễu)
4. **Dùng trong nhà** để kết quả tốt nhất
5. **Module cần 100ms để ổn định** sau power-on

---

**Enjoy your distance sensing! 📏✨**
