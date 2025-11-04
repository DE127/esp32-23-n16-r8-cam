# 🔧 OV5640 Auto Focus Troubleshooting

## ❌ Lỗi: `AF timeout or failed, status: 0x0`

### Nguyên Nhân Chính:

#### 1. **AF Firmware Chưa Được Khởi Tạo Đúng**
- OV5640 có AF firmware riêng trong chip
- Cần sequence reset → release → idle để firmware sẵn sàng
- Nếu không init đúng → status luôn là 0x00

#### 2. **Thiếu Ánh Sáng**
- AF cần đủ ánh sáng để phát hiện contrast
- Trong môi trường tối → AF không thể tìm focus point
- **Giải pháp**: Bật đèn flash hoặc di chuyển đến chỗ sáng hơn

#### 3. **Khoảng Cách Không Phù Hợp**
- OV5640 AF range: **10cm - ∞**
- Optimal range: **30cm - 2m**
- Quá gần (< 30cm) → AF khó lock focus
- **Giải pháp**: Giữ khoảng cách 50cm-1m

#### 4. **Module OV5640 Không Có AF Motor**
- Một số module OV5640 giá rẻ KHÔNG có AF motor
- Chỉ có sensor OV5640 nhưng lens cố định (fixed focus)
- **Cách kiểm tra**: Nghe âm thanh motor khi trigger AF

## ✅ Giải Pháp Đã Áp Dụng

### 1. **AF Firmware Init Sequence Mới**
```c
// Step 1: Reset AF MCU
s->set_reg(s, 0x3000, 0xFF, 0x20);  // Reset
vTaskDelay(pdMS_TO_TICKS(50));

// Step 2: Clear registers
s->set_reg(s, 0x3022, 0xFF, 0x00);  // Clear mode
s->set_reg(s, 0x3023, 0xFF, 0x00);  // Clear commands
vTaskDelay(pdMS_TO_TICKS(100));

// Step 3: Release AF firmware
s->set_reg(s, 0x3000, 0xFF, 0x00);  // Release from reset
vTaskDelay(pdMS_TO_TICKS(200));     // Wait for boot

// Step 4: Idle mode
s->set_reg(s, 0x3022, 0xFF, 0x06);  // AF Idle (ready)
vTaskDelay(pdMS_TO_TICKS(100));

// Step 5: Release focus
s->set_reg(s, 0x3022, 0xFF, 0x08);  // AF Release
```

**Lý do**: Sequence này đảm bảo AF firmware được khởi động đúng cách.

### 2. **Single AF Trigger Với Idle First**
```c
// Idle trước khi trigger
s->set_reg(s, 0x3022, 0xFF, 0x06);  // AF Idle
vTaskDelay(pdMS_TO_TICKS(50));

// Single AF mode
s->set_reg(s, 0x3022, 0xFF, 0x03);  // Single AF
vTaskDelay(pdMS_TO_TICKS(50));
s->set_reg(s, 0x3023, 0xFF, 0x01);  // Start AF
```

**Lý do**: Phải về Idle trước khi chuyển sang Single AF mode.

### 3. **Status Polling Chi Tiết**
```c
while (retry < 30) {  // Max 3s
    af_status = s->get_reg(s, 0x3029, 0xFF);
    
    if (af_status == 0x10) {  // Success
        break;
    }
    
    // Log progress mỗi 500ms
    if (retry % 5 == 0) {
        ESP_LOGI(TAG, "AF in progress... status: 0x%x", af_status);
    }
    retry++;
}
```

**Kết quả**: Hiển thị status rõ ràng thay vì chỉ timeout.

### 4. **UI Feedback Trực Quan**
- ⏳ Màu cam: Đang lấy nét
- ✅ Màu xanh: Thành công
- ⚠️ Màu vàng: Timeout/cảnh báo
- ❌ Màu đỏ: Lỗi

## 🔍 Cách Debug AF

### 1. **Kiểm Tra Log Serial**
```
I (12345) ESP32-CAM: Initializing OV5640 Auto Focus...
I (12456) ESP32-CAM: Auto Focus firmware initialized - Ready for manual AF trigger

// Khi nhấn nút AF:
I (23456) ESP32-CAM: Auto Focus triggered by user
I (23457) ESP32-CAM: AF firmware status before trigger: 0x00
I (23458) ESP32-CAM: Starting Single AF cycle...
I (23659) ESP32-CAM: AF in progress... status: 0x00 (retry 0/30)
I (24159) ESP32-CAM: AF in progress... status: 0x01 (retry 5/30)
I (24659) ESP32-CAM: AF in progress... status: 0x02 (retry 10/30)
I (25159) ESP32-CAM: Auto Focus SUCCESS! (status: 0x10)
```

### 2. **Ý Nghĩa Status Codes (Register 0x3029)**
| Status | Ý Nghĩa | Hành Động |
|--------|---------|-----------|
| `0x00` | Idle/Not started | Firmware chưa nhận lệnh hoặc chưa init |
| `0x01` | AF Starting | Bắt đầu quá trình AF |
| `0x02` | AF Searching | Đang tìm focus point |
| `0x10` | **AF Success** | ✅ Đã lấy nét thành công |
| `0x20` | AF Failed | ❌ Không tìm được focus (thiếu sáng, không có vật thể) |

### 3. **Test Checklist**

#### ✅ Test 1: Kiểm Tra AF Firmware Init
```
1. Flash firmware mới
2. Mở serial monitor
3. Tìm dòng: "Auto Focus firmware initialized"
4. Nếu không thấy → Module không hỗ trợ AF hoặc I2C lỗi
```

#### ✅ Test 2: Kiểm Tra Ánh Sáng
```
1. Đặt camera ở chỗ sáng (cửa sổ, đèn bàn)
2. Nhấn nút AF
3. Quan sát log: status có chuyển từ 0x00 → 0x01/0x02?
4. Nếu không → Thêm ánh sáng hoặc bật Flash
```

#### ✅ Test 3: Kiểm Tra Khoảng Cách
```
1. Đặt vật thể cách camera 50cm
2. Vật thể có chi tiết (sách, bàn phím, bức tranh)
3. Nhấn AF
4. Nếu vẫn timeout → Thử khoảng cách khác
```

#### ✅ Test 4: Kiểm Tra AF Motor
```
1. Nghe kỹ khi nhấn nút AF
2. Có nghe âm thanh "tick tick" nhỏ?
   - CÓ → Module có AF motor, firmware lỗi
   - KHÔNG → Module KHÔNG có AF motor (fixed focus)
```

## 🚨 Nếu Vẫn Không Hoạt Động

### Option 1: Module Không Có AF Motor
Một số module OV5640 giá rẻ chỉ có sensor nhưng lens cố định:

**Giải pháp**:
1. Chấp nhận fixed focus (lấy nét ở 1-2m)
2. Tắt AF trong code:
```c
// Comment out toàn bộ phần AF init
// if (s->set_reg) {
//     ESP_LOGI(TAG, "Initializing OV5640 Auto Focus...");
//     ...
// }
```
3. Tăng sharpness để bù:
```c
s->set_sharpness(s, 2);  // MAX
s->set_denoise(s, 0);    // TẮT
```

### Option 2: Thử AF Mode Khác

#### Continuous AF (Tự động liên tục):
```c
// Trong init_camera():
s->set_reg(s, 0x3022, 0xFF, 0x04);  // Continuous AF mode
vTaskDelay(pdMS_TO_TICKS(300));
```

**Ưu điểm**: Tự động lấy nét khi scene thay đổi  
**Nhược điểm**: Tiêu tốn pin hơn, có thể hunting (focus liên tục)

#### Zone AF (Lấy nét theo vùng):
```c
// Trigger AF ở vùng giữa màn hình
s->set_reg(s, 0x3025, 0xFF, 0x01);  // Zone 1 (center)
s->set_reg(s, 0x3022, 0xFF, 0x03);  // Single AF
```

### Option 3: Manual Focus Simulation
Nếu AF không hoạt động, dùng sharpness cao + optimal distance:

```c
// Tắt AF hoàn toàn
// Tối ưu cho khoảng cách 50cm-1m

s->set_sharpness(s, 2);      // MAX
s->set_contrast(s, 2);       // MAX
s->set_denoise(s, 0);        // TẮT
s->set_dcw(s, 0);            // TẮT downsize
config.jpeg_quality = 4;     // Quality cao nhất

// Hướng dẫn user:
// "Đặt camera cách vật thể 50cm-1m để có ảnh rõ nhất"
```

## 📊 AF Register Reference (OV5640)

| Register | Chức Năng | Values |
|----------|-----------|--------|
| `0x3000` | AF MCU Control | 0x20=Reset, 0x00=Release |
| `0x3022` | AF Mode | 0x00=Off, 0x03=Single, 0x04=Continuous, 0x06=Idle, 0x08=Release |
| `0x3023` | AF Command | 0x01=Start, 0x00=Stop |
| `0x3024` | AF Zone | 0x00=Center, 0x01-0x04=Zones |
| `0x3025` | AF Zone Config | Zone selection |
| `0x3029` | **AF Status** | **0x10=Success**, 0x00=Idle, 0x01=Start, 0x02=Search, 0x20=Fail |

## 🎯 Kết Luận

### AF Hoạt Động:
```
✅ Firmware init success log
✅ Status chuyển từ 0x00 → 0x01 → 0x02 → 0x10
✅ Nghe thấy âm thanh motor "tick tick"
✅ Ảnh rõ hơn sau khi AF
→ Module có AF, code đúng!
```

### AF KHÔNG Hoạt Động:
```
❌ Status luôn là 0x00
❌ Không nghe thấy âm thanh motor
❌ Timeout sau 3s
→ Module KHÔNG có AF motor (fixed focus)
→ Dùng giải pháp Option 3 (Manual Focus Simulation)
```

---

**Build & Test:**
```powershell
idf.py build flash monitor
```

Quan sát log khi nhấn nút AF để xác định vấn đề!
