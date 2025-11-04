/*
 * ESP32-S3 Camera WiFi Capture (On-Demand) with LED Control
 * Chụp ảnh theo yêu cầu thay vì stream liên tục để giảm nhiệt
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "nvs_flash.h"
#include "esp_camera.h"
#include "esp_http_server.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"

static const char *TAG = "ESP32-CAM";

// Cấu hình WiFi Access Point
#define WIFI_SSID      "ESP32-CAM-S3"
#define WIFI_PASS      "12345678"
#define WIFI_CHANNEL   1
#define MAX_STA_CONN   4

// GPIO cho LED Flash (dựa vào pinout ESP32-S3-CAM)
#define LED_GPIO       GPIO_NUM_48  // Thường LED flash ở GPIO48 trên ESP32-S3

// Cấu hình camera pins cho ESP32-S3 (dựa vào hình pinout của bạn)
#define CAM_PIN_PWDN    -1
#define CAM_PIN_RESET   -1
#define CAM_PIN_XCLK    GPIO_NUM_15  // CAM_XCLK
#define CAM_PIN_SIOD    GPIO_NUM_4   // CAM_SDA
#define CAM_PIN_SIOC    GPIO_NUM_5   // CAM_SCL

#define CAM_PIN_D7      GPIO_NUM_16  // CAM_D7
#define CAM_PIN_D6      GPIO_NUM_17  // CAM_D6
#define CAM_PIN_D5      GPIO_NUM_18  // CAM_D5
#define CAM_PIN_D4      GPIO_NUM_12  // CAM_D4
#define CAM_PIN_D3      GPIO_NUM_10  // CAM_D3
#define CAM_PIN_D2      GPIO_NUM_8   // CAM_D2
#define CAM_PIN_D1      GPIO_NUM_9   // CAM_D1
#define CAM_PIN_D0      GPIO_NUM_11  // CAM_D0
#define CAM_PIN_VSYNC   GPIO_NUM_6   // CAM_VSYNC
#define CAM_PIN_HREF    GPIO_NUM_7   // CAM_HREF
#define CAM_PIN_PCLK    GPIO_NUM_13  // CAM_PCLK

// VL53L0X I2C Configuration - THAY ĐỔI GPIO ĐỂ TRÁNH XUNG ĐỘT VỚI CAMERA!
// Camera đã dùng GPIO8=CAM_D2, GPIO9=CAM_D1 → Không thể dùng cho VL53L0X
// GPIO1/2 không hoạt động → Thử GPIO an toàn hơn: GPIO21 (SDA), GPIO47 (SCL)
#define I2C_MASTER_SCL_IO    GPIO_NUM_47  // VL53L0X SCL (I2C safe pin)
#define I2C_MASTER_SDA_IO    GPIO_NUM_21  // VL53L0X SDA (I2C safe pin)
#define I2C_MASTER_NUM       I2C_NUM_0    // Dùng I2C_NUM_0 (Camera dùng I2C_NUM_1)
#define I2C_MASTER_FREQ_HZ   100000       // 100kHz
#define VL53L0X_I2C_ADDR     0x29         // Default I2C address
#define VL53L0X_XSHUT_GPIO   GPIO_NUM_14  // XSHUT pin (shutdown/enable)

// VL53L0X Registers
#define VL53L0X_REG_IDENTIFICATION_MODEL_ID         0xC0
#define VL53L0X_REG_SYSRANGE_START                  0x00
#define VL53L0X_REG_RESULT_RANGE_STATUS             0x14
#define VL53L0X_SYSTEM_SEQUENCE_CONFIG              0x01
#define VL53L0X_SYSTEM_INTERRUPT_CONFIG_GPIO        0x0A
#define VL53L0X_GPIO_HV_MUX_ACTIVE_HIGH             0x84
#define VL53L0X_SYSTEM_INTERRUPT_CLEAR              0x0B

#define VL53L0X_TIMEOUT_MS  500

static bool led_state = false;
static httpd_handle_t camera_httpd = NULL;
static bool camera_initialized = false;
static bool vl53l0x_initialized = false;
static i2c_master_bus_handle_t i2c_bus_handle = NULL;
static i2c_master_dev_handle_t vl53l0x_handle = NULL;

// HTML page với giao diện chụp ảnh
static const char INDEX_HTML[] = 
"<!DOCTYPE html>"
"<html>"
"<head>"
"    <meta charset=\"UTF-8\">"
"    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">"
"    <title>ESP32-S3 OV5640 Camera</title>"
"    <style>"
"        body { font-family: Arial, sans-serif; text-align: center; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); margin: 0; padding: 20px; color: white; }"
"        h1 { margin-bottom: 10px; text-shadow: 2px 2px 4px rgba(0,0,0,0.3); }"
"        .container { max-width: 1200px; margin: 0 auto; background: rgba(255,255,255,0.1); border-radius: 15px; padding: 20px; box-shadow: 0 8px 32px 0 rgba(31, 38, 135, 0.37); backdrop-filter: blur(4px); border: 1px solid rgba(255,255,255,0.18); }"
"        img { width: 100%; max-width: 1200px; border-radius: 10px; box-shadow: 0 4px 6px rgba(0,0,0,0.3); margin: 20px 0; display: none; }"
"        img.show { display: block; margin: 20px auto; }"
"        .controls { margin-top: 20px; }"
"        button { background: linear-gradient(45deg, #f093fb 0%, #f5576c 100%); color: white; border: none; padding: 15px 40px; margin: 10px; font-size: 18px; font-weight: bold; border-radius: 50px; cursor: pointer; transition: all 0.3s; box-shadow: 0 4px 15px 0 rgba(252, 104, 110, 0.75); }"
"        button:hover { transform: translateY(-2px); box-shadow: 0 6px 20px 0 rgba(252, 104, 110, 0.85); }"
"        button:active { transform: translateY(0); }"
"        button:disabled { opacity: 0.5; cursor: not-allowed; }"
"        .status { margin: 15px 0; padding: 10px; background: rgba(255,255,255,0.2); border-radius: 8px; font-size: 16px; }"
"        .led-on { background: linear-gradient(45deg, #56ab2f 0%, #a8e063 100%); }"
"        .capture-btn { background: linear-gradient(45deg, #56ab2f 0%, #a8e063 100%); }"
"    </style>"
"</head>"
"<body>"
"    <div class=\"container\">"
"        <h1>ESP32-S3 OV5640 Camera (5MP)</h1>"
"        <div class=\"status\" id=\"status\">⚡ HD (1280x720) - Sharpness MAX - Nhan nut LAY NET truoc khi chup!</div>"
"        <img id=\"photo\" alt=\"Captured Photo\">"
"        <div class=\"controls\">"
"            <button onclick=\"autoFocus()\" id=\"afBtn\" style=\"background: linear-gradient(45deg, #FF6B6B 0%, #FFE66D 100%); font-size: 20px; padding: 18px 50px;\">🎯 LAY NET (AF)</button><br>"
"            <button class=\"capture-btn\" onclick=\"capturePhoto()\" id=\"captureBtn\">📸 Chup Anh HD</button>"
"            <button onclick=\"measureDistance()\" id=\"distBtn\" style=\"background: linear-gradient(45deg, #667eea 0%, #764ba2 100%);\">📏 Do Khoang Cach</button>"
"            <button onclick=\"toggleLED()\" id=\"ledBtn\">💡 Bat Den Flash</button>"
"            <button onclick=\"downloadPhoto()\">⬇️ Tai Anh</button>"
"        </div>"
"        <div class=\"status\" id=\"distanceStatus\" style=\"background: rgba(102, 126, 234, 0.2); display: none;\"></div>"
"        <div class=\"status\">"
"            <p><b>🔥 Huong dan:</b> 1️⃣ Nhan <b>LAY NET</b> → Doi 2-3s → 2️⃣ Nhan <b>CHUP ANH</b></p>"
"            <p>Camera: OV5640 5MP (Auto Focus) | Resolution: HD 1280x720 | Quality: HIGH</p>"
"            <p>Sensor: VL53L0X ToF (Laser Distance) | Range: 30mm - 2000mm | Accuracy: ±3%</p>"
"            <p>WiFi: ESP32-CAM-S3 | Password: 12345678 | IP: 192.168.4.1</p>"
"        </div>"
"    </div>"
"    <script>"
"        let ledState = false;"
"        let photoCount = 0;"
"        let captureTimeout = null;"
"        let isCapturing = false;"
"        let currentObjectURL = null;"
"        function capturePhoto() {"
"            if(isCapturing) {"
"                console.log('Already capturing, please wait...');"
"                return;"
"            }"
"            const btn = document.getElementById('captureBtn');"
"            const img = document.getElementById('photo');"
"            isCapturing = true;"
"            btn.disabled = true;"
"            document.getElementById('status').textContent = 'Dang chup anh...';"
"            if(captureTimeout) clearTimeout(captureTimeout);"
"            if(currentObjectURL) {"
"                URL.revokeObjectURL(currentObjectURL);"
"                currentObjectURL = null;"
"            }"
"            const timestamp = new Date().getTime();"
"            const controller = new AbortController();"
"            const timeoutId = setTimeout(() => controller.abort(), 45000);"
"            fetch('/capture?t=' + timestamp, {"
"                method: 'GET',"
"                cache: 'no-cache',"
"                signal: controller.signal"
"            })"
"                .then(response => {"
"                    clearTimeout(timeoutId);"
"                    if (!response.ok) throw new Error('HTTP error ' + response.status);"
"                    return response.blob();"
"                })"
"                .then(blob => {"
"                    if(blob.size < 100) {"
"                        throw new Error('Image too small');"
"                    }"
"                    currentObjectURL = URL.createObjectURL(blob);"
"                    img.onload = function() {"
"                        img.classList.add('show');"
"                        document.getElementById('status').textContent = 'Chup anh thanh cong! (' + Math.round(blob.size/1024) + ' KB)';"
"                        isCapturing = false;"
"                        btn.disabled = false;"
"                        photoCount++;"
"                    };"
"                    img.onerror = function() {"
"                        document.getElementById('status').textContent = 'Loi hien thi anh!';"
"                        isCapturing = false;"
"                        btn.disabled = false;"
"                        if(currentObjectURL) {"
"                            URL.revokeObjectURL(currentObjectURL);"
"                            currentObjectURL = null;"
"                        }"
"                    };"
"                    img.src = currentObjectURL;"
"                })"
"                .catch(err => {"
"                    clearTimeout(timeoutId);"
"                    console.error('Capture error:', err);"
"                    let errMsg = err.name === 'AbortError' ? 'Timeout! Camera qua cham.' : err.message;"
"                    document.getElementById('status').textContent = 'Loi: ' + errMsg + '. Thu lai sau 2s...';"
"                    img.classList.remove('show');"
"                    isCapturing = false;"
"                    captureTimeout = setTimeout(() => {"
"                        btn.disabled = false;"
"                        document.getElementById('status').textContent = 'San sang chup lai';"
"                    }, 2000);"
"                });"
"        }"
"        function toggleLED() {"
"            ledState = !ledState;"
"            fetch('/led?state=' + (ledState ? '1' : '0'))"
"                .then(response => response.text())"
"                .then(data => {"
"                    const btn = document.getElementById('ledBtn');"
"                    if(ledState) {"
"                        btn.textContent = 'Tat Den Flash';"
"                        btn.classList.add('led-on');"
"                    } else {"
"                        btn.textContent = 'Bat Den Flash';"
"                        btn.classList.remove('led-on');"
"                    }"
"                    document.getElementById('status').textContent = data;"
"                })"
"                .catch(err => {"
"                    document.getElementById('status').textContent = 'Loi: ' + err;"
"                });"
"        }"
"        function autoFocus() {"
"            const btn = document.getElementById('afBtn');"
"            const statusDiv = document.getElementById('status');"
"            btn.disabled = true;"
"            statusDiv.style.background = 'rgba(255, 165, 0, 0.3)';"
"            statusDiv.textContent = '⏳ Dang lay net... (3s)';"
"            const startTime = Date.now();"
"            fetch('/autofocus')"
"                .then(response => response.text())"
"                .then(data => {"
"                    const duration = ((Date.now() - startTime) / 1000).toFixed(1);"
"                    if (data.includes('thanh cong')) {"
"                        statusDiv.style.background = 'rgba(76, 175, 80, 0.3)';"
"                        statusDiv.textContent = '✅ ' + data + ' (' + duration + 's)';"
"                    } else {"
"                        statusDiv.style.background = 'rgba(255, 152, 0, 0.3)';"
"                        statusDiv.textContent = data;"
"                    }"
"                    btn.disabled = false;"
"                })"
"                .catch(err => {"
"                    statusDiv.style.background = 'rgba(244, 67, 54, 0.3)';"
"                    statusDiv.textContent = '❌ Loi lay net: ' + err.message;"
"                    btn.disabled = false;"
"                });"
"        }"
"        function measureDistance() {"
"            const btn = document.getElementById('distBtn');"
"            const distDiv = document.getElementById('distanceStatus');"
"            btn.disabled = true;"
"            distDiv.style.display = 'block';"
"            distDiv.style.background = 'rgba(102, 126, 234, 0.3)';"
"            distDiv.textContent = '⏳ Dang do khoang cach... (10 lan do)';"
"            const startTime = Date.now();"
"            fetch('/distance')"
"                .then(response => response.text())"
"                .then(data => {"
"                    const duration = ((Date.now() - startTime) / 1000).toFixed(1);"
"                    if (data.includes('thanh cong')) {"
"                        distDiv.style.background = 'rgba(76, 175, 80, 0.3)';"
"                    } else if (data.includes('Khong do duoc')) {"
"                        distDiv.style.background = 'rgba(244, 67, 54, 0.3)';"
"                    }"
"                    distDiv.innerHTML = data.replace(/\\n/g, '<br>') + '<br><small>Thoi gian: ' + duration + 's</small>';"
"                    btn.disabled = false;"
"                })"
"                .catch(err => {"
"                    distDiv.style.background = 'rgba(244, 67, 54, 0.3)';"
"                    distDiv.textContent = '❌ Loi do khoang cach: ' + err.message;"
"                    btn.disabled = false;"
"                });"
"        }"
"        function downloadPhoto() {"
"            const img = document.getElementById('photo');"
"            if(img.src && img.classList.contains('show')) {"
"                const a = document.createElement('a');"
"                a.href = img.src;"
"                a.download = 'ESP32-CAM-' + Date.now() + '.jpg';"
"                a.click();"
"                document.getElementById('status').textContent = 'Dang tai anh...';"
"            } else {"
"                document.getElementById('status').textContent = 'Chua co anh de tai!';"
"            }"
"        }"
"    </script>"
"</body>"
"</html>";

// Khởi tạo XSHUT GPIO cho VL53L0X
static esp_err_t init_vl53l0x_gpio(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << VL53L0X_XSHUT_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "VL53L0X XSHUT GPIO config failed");
        return ret;
    }
    
    // Enable VL53L0X (XSHUT = HIGH)
    gpio_set_level(VL53L0X_XSHUT_GPIO, 1);
    ESP_LOGI(TAG, "VL53L0X XSHUT enabled on GPIO%d", VL53L0X_XSHUT_GPIO);
    
    return ESP_OK;
}

// Khởi tạo I2C cho VL53L0X (New driver)
static esp_err_t init_i2c(void) {
    // Create I2C bus
    i2c_master_bus_config_t bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_MASTER_NUM,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    
    esp_err_t ret = i2c_new_master_bus(&bus_config, &i2c_bus_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus init failed: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // Add VL53L0X device
    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = VL53L0X_I2C_ADDR,
        .scl_speed_hz = I2C_MASTER_FREQ_HZ,
    };
    
    ret = i2c_master_bus_add_device(i2c_bus_handle, &dev_config, &vl53l0x_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "VL53L0X device add failed: %s", esp_err_to_name(ret));
        i2c_del_master_bus(i2c_bus_handle);
        return ret;
    }
    
    ESP_LOGI(TAG, "I2C initialized on SDA=%d, SCL=%d", I2C_MASTER_SDA_IO, I2C_MASTER_SCL_IO);
    
    // I2C Scanner - tìm tất cả thiết bị trên bus
    ESP_LOGI(TAG, "Scanning I2C bus...");
    bool found = false;
    for (uint8_t addr = 0x03; addr < 0x78; addr++) {
        i2c_device_config_t scan_config = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = addr,
            .scl_speed_hz = I2C_MASTER_FREQ_HZ,
        };
        i2c_master_dev_handle_t scan_handle;
        if (i2c_master_bus_add_device(i2c_bus_handle, &scan_config, &scan_handle) == ESP_OK) {
            uint8_t dummy_reg = 0;
            uint8_t dummy_data = 0;
            if (i2c_master_transmit_receive(scan_handle, &dummy_reg, 1, &dummy_data, 1, 100) == ESP_OK) {
                ESP_LOGI(TAG, "  Found device at 0x%02X", addr);
                found = true;
            }
            i2c_master_bus_rm_device(scan_handle);
        }
    }
    if (!found) {
        ESP_LOGW(TAG, "No I2C devices found! Check wiring.");
    }
    
    return ESP_OK;
}

// I2C helper functions cho VL53L0X (New driver)
static esp_err_t vl53l0x_write_byte(uint8_t reg, uint8_t data) {
    uint8_t write_buf[2] = {reg, data};
    return i2c_master_transmit(vl53l0x_handle, write_buf, 2, 1000);
}

static esp_err_t vl53l0x_read_byte(uint8_t reg, uint8_t *data) {
    return i2c_master_transmit_receive(vl53l0x_handle, &reg, 1, data, 1, 1000);
}

static esp_err_t vl53l0x_read_word(uint8_t reg, uint16_t *data) {
    uint8_t buf[2];
    esp_err_t ret = i2c_master_transmit_receive(vl53l0x_handle, &reg, 1, buf, 2, 1000);
    
    if (ret == ESP_OK) {
        *data = (buf[0] << 8) | buf[1];
    }
    return ret;
}

// Khởi tạo VL53L0X (Simple mode)
static esp_err_t init_vl53l0x(void) {
    uint8_t model_id = 0;
    
    // Đọc Model ID để kiểm tra kết nối
    if (vl53l0x_read_byte(VL53L0X_REG_IDENTIFICATION_MODEL_ID, &model_id) != ESP_OK) {
        ESP_LOGE(TAG, "VL53L0X: Failed to read Model ID");
        return ESP_FAIL;
    }
    
    if (model_id != 0xEE) {
        ESP_LOGE(TAG, "VL53L0X: Wrong Model ID: 0x%02X (expected 0xEE)", model_id);
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "VL53L0X Model ID: 0x%02X ✓", model_id);
    
    // Basic initialization sequence
    vl53l0x_write_byte(0x88, 0x00);
    vl53l0x_write_byte(0x80, 0x01);
    vl53l0x_write_byte(0xFF, 0x01);
    vl53l0x_write_byte(0x00, 0x00);
    vl53l0x_write_byte(0x91, 0x3C);
    vl53l0x_write_byte(0x00, 0x01);
    vl53l0x_write_byte(0xFF, 0x00);
    vl53l0x_write_byte(0x80, 0x00);
    
    vl53l0x_initialized = true;
    ESP_LOGI(TAG, "VL53L0X initialized successfully (Single Ranging Mode)");
    return ESP_OK;
}

// Đo khoảng cách 1 lần
static int16_t vl53l0x_read_range_single(void) {
    // Start ranging
    vl53l0x_write_byte(VL53L0X_REG_SYSRANGE_START, 0x01);
    
    // Đợi đo xong (polling)
    uint8_t status = 0;
    int timeout = 0;
    while (timeout < 100) {  // 100 x 10ms = 1s timeout
        vTaskDelay(pdMS_TO_TICKS(10));
        vl53l0x_read_byte(VL53L0X_REG_RESULT_RANGE_STATUS, &status);
        if (status & 0x01) break;  // Bit 0 = Range ready
        timeout++;
    }
    
    if (timeout >= 100) {
        ESP_LOGW(TAG, "VL53L0X measurement timeout");
        return -1;
    }
    
    // Đọc kết quả (register 0x14 + 10 = 0x1E, 0x1F)
    uint16_t range_mm = 0;
    if (vl53l0x_read_word(0x1E, &range_mm) != ESP_OK) {
        return -1;
    }
    
    // Clear interrupt
    vl53l0x_write_byte(VL53L0X_SYSTEM_INTERRUPT_CLEAR, 0x01);
    
    return (int16_t)range_mm;
}

// Khởi tạo camera OV5640 với cấu hình tối ưu
static esp_err_t init_camera(void) {
    camera_config_t config;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;
    config.pin_d0 = CAM_PIN_D0;
    config.pin_d1 = CAM_PIN_D1;
    config.pin_d2 = CAM_PIN_D2;
    config.pin_d3 = CAM_PIN_D3;
    config.pin_d4 = CAM_PIN_D4;
    config.pin_d5 = CAM_PIN_D5;
    config.pin_d6 = CAM_PIN_D6;
    config.pin_d7 = CAM_PIN_D7;
    config.pin_xclk = CAM_PIN_XCLK;
    config.pin_pclk = CAM_PIN_PCLK;
    config.pin_vsync = CAM_PIN_VSYNC;
    config.pin_href = CAM_PIN_HREF;
    config.pin_sccb_sda = CAM_PIN_SIOD;
    config.pin_sccb_scl = CAM_PIN_SIOC;
    config.pin_pwdn = CAM_PIN_PWDN;
    config.pin_reset = CAM_PIN_RESET;
    config.sccb_i2c_port = I2C_NUM_0;  // Camera dùng I2C port 0, VL53L0X dùng port 1
    config.xclk_freq_hz = 20000000;  // OV5640 tốt nhất ở 20MHz
    config.frame_size = FRAMESIZE_HD;  // 1280x720 - giảm từ UXGA để tránh timeout WiFi
    config.pixel_format = PIXFORMAT_JPEG;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.jpeg_quality = 6;  // 6 thay vì 10 - chất lượng cao hơn (4-8 là tốt nhất)
    config.fb_count = 2;  // 2 buffers cho OV5640 để giảm lag

    // Khởi tạo camera
    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Camera Init Failed: 0x%x", err);
        return err;
    }

    // Cài đặt sensor OV5640 tối ưu
    sensor_t *s = esp_camera_sensor_get();
    if (s == NULL) {
        ESP_LOGE(TAG, "Failed to get camera sensor");
        return ESP_FAIL;
    }
    
    // Kiểm tra sensor ID
    if (s->id.PID == OV5640_PID) {
        ESP_LOGI(TAG, "OV5640 camera detected!");
        
        // Cài đặt tối ưu cho OV5640 - Tối đa hóa độ sắc nét
        s->set_brightness(s, 1);     // +1 để sáng hơn (giúp AF hoạt động tốt)
        s->set_contrast(s, 2);       // +2 MAX contrast để chi tiết rõ hơn
        s->set_saturation(s, 1);     // +1 để màu sắc sống động hơn
        s->set_special_effect(s, 0); // 0 - No Effect
        s->set_whitebal(s, 1);       // Enable auto white balance
        s->set_awb_gain(s, 1);       // Enable AWB gain
        s->set_wb_mode(s, 0);        // 0 = Auto
        s->set_exposure_ctrl(s, 1);  // Enable AEC
        s->set_aec2(s, 1);           // Enable AEC DSP
        s->set_ae_level(s, 1);       // +1 để sáng hơn 1 chút
        s->set_aec_value(s, 400);    // 400 thay vì 300 (sáng hơn)
        s->set_gain_ctrl(s, 1);      // Enable AGC
        s->set_agc_gain(s, 5);       // 5 thay vì 0 (tăng gain nhẹ)
        s->set_gainceiling(s, (gainceiling_t)6);  // Max gain
        s->set_bpc(s, 1);            // Enable BPC
        s->set_wpc(s, 1);            // Enable WPC
        s->set_raw_gma(s, 1);        // Enable Raw GMA
        s->set_lenc(s, 1);           // Enable lens correction
        s->set_hmirror(s, 0);        // 0 = no mirror
        s->set_vflip(s, 0);          // 0 = no flip
        s->set_dcw(s, 0);            // **TẮT DCW** - Downsize làm mờ ảnh!
        s->set_colorbar(s, 0);       // Disable colorbar
        
        // **QUAN TRỌNG**: Sharpness và Denoise
        s->set_sharpness(s, 2);      // +2 MAX sharpness
        s->set_denoise(s, 0);        // Tắt hoàn toàn denoise
        
        ESP_LOGI(TAG, "OV5640 configured: HD (1280x720), JPEG Q6, Sharpness +2, Contrast +2, DCW OFF");
        
        // *** QUAN TRỌNG: Enable Auto Focus cho OV5640 ***
        ESP_LOGI(TAG, "Initializing OV5640 Auto Focus...");
        
        // OV5640 AF firmware initialization sequence
        if (s->set_reg) {
            // Step 1: Release AF firmware (cần thiết cho một số module)
            s->set_reg(s, 0x3000, 0xFF, 0x20);  // Reset AF MCU
            vTaskDelay(pdMS_TO_TICKS(50));
            
            // Step 2: Reset AF registers
            s->set_reg(s, 0x3022, 0xFF, 0x00);  // Clear AF mode
            s->set_reg(s, 0x3023, 0xFF, 0x00);  // Clear AF commands
            s->set_reg(s, 0x3024, 0xFF, 0x00);
            vTaskDelay(pdMS_TO_TICKS(100));
            
            // Step 3: Enable AF firmware
            s->set_reg(s, 0x3000, 0xFF, 0x00);  // Release from reset
            vTaskDelay(pdMS_TO_TICKS(200));     // Đợi firmware khởi động
            
            // Step 4: Idle mode (sẵn sàng nhận lệnh)
            s->set_reg(s, 0x3022, 0xFF, 0x06);  // AF Idle mode
            vTaskDelay(pdMS_TO_TICKS(100));
            
            // Step 5: Release focus (về vị trí mặc định)
            s->set_reg(s, 0x3022, 0xFF, 0x08);  // AF Release
            vTaskDelay(pdMS_TO_TICKS(100));
            
            ESP_LOGI(TAG, "Auto Focus firmware initialized - Ready for manual AF trigger");
        }
        
    } else {
        ESP_LOGW(TAG, "Unknown camera sensor (PID: 0x%x), using default settings", s->id.PID);
        
        // Default settings cho camera khác
        s->set_brightness(s, 0);
        s->set_contrast(s, 0);
        s->set_saturation(s, 0);
        s->set_whitebal(s, 1);
        s->set_awb_gain(s, 1);
        s->set_exposure_ctrl(s, 1);
        s->set_aec2(s, 0);
        s->set_gain_ctrl(s, 1);
        s->set_agc_gain(s, 0);
        s->set_gainceiling(s, (gainceiling_t)0);
        s->set_bpc(s, 0);
        s->set_wpc(s, 1);
        s->set_raw_gma(s, 1);
        s->set_lenc(s, 1);
        s->set_hmirror(s, 0);
        s->set_vflip(s, 0);
        s->set_dcw(s, 1);
        s->set_colorbar(s, 0);
    }

    camera_initialized = true;
    ESP_LOGI(TAG, "Camera initialized - On-demand capture mode to reduce heat");
    
    // Delay để camera OV5640 ổn định (cần thời gian khởi động)
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // Chụp thử một ảnh để đảm bảo OV5640 hoạt động
    ESP_LOGI(TAG, "Testing camera capture...");
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) {
        ESP_LOGI(TAG, "✓ Test capture OK! Size: %d bytes, Resolution: %dx%d", 
                 fb->len, fb->width, fb->height);
        esp_camera_fb_return(fb);
    } else {
        ESP_LOGE(TAG, "✗ Test capture FAILED! Camera may not work properly");
        return ESP_FAIL;
    }
    
    return ESP_OK;
}

// HTTP handler cho trang chủ
static esp_err_t index_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "identity");
    return httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
}

// HTTP handler cho chụp ảnh (thay vì stream liên tục)
static esp_err_t capture_handler(httpd_req_t *req) {
    camera_fb_t *fb = NULL;
    esp_err_t res = ESP_OK;
    size_t fb_len = 0;
    int retry_count = 0;
    const int max_retries = 3;
    
    ESP_LOGI(TAG, "Capturing photo request received...");
    
    // Kiểm tra camera đã khởi tạo chưa
    if (!camera_initialized) {
        ESP_LOGE(TAG, "Camera not initialized");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Camera not initialized");
        return ESP_FAIL;
    }
    
    // Delay nhỏ để tránh conflict nếu camera đang busy
    vTaskDelay(pdMS_TO_TICKS(50));
    
    // Thử chụp với retry
    while (retry_count < max_retries && !fb) {
        if (retry_count > 0) {
            ESP_LOGW(TAG, "Retry %d/%d...", retry_count, max_retries);
            vTaskDelay(pdMS_TO_TICKS(200));
        }
        
        fb = esp_camera_fb_get();
        retry_count++;
    }
    
    if (!fb) {
        ESP_LOGE(TAG, "Camera capture failed after %d retries", max_retries);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Camera capture failed");
        return ESP_FAIL;
    }
    
    fb_len = fb->len;
    ESP_LOGI(TAG, "Frame buffer obtained, size: %d bytes, format: %d", fb_len, fb->format);

    // Set headers với Connection: close để đóng connection sau khi gửi
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");
    httpd_resp_set_hdr(req, "Connection", "close");  // Đóng connection sau khi gửi

    // Gửi ảnh
    if (fb->format == PIXFORMAT_JPEG) {
        ESP_LOGI(TAG, "Sending JPEG image directly");
        res = httpd_resp_send(req, (const char *)fb->buf, fb->len);
        if (res != ESP_OK) {
            ESP_LOGE(TAG, "Failed to send response: %d", res);
        }
    } else {
        // Chuyển đổi sang JPEG nếu cần
        ESP_LOGI(TAG, "Converting to JPEG...");
        size_t jpg_buf_len = 0;
        uint8_t *jpg_buf = NULL;
        bool jpeg_converted = frame2jpg(fb, 80, &jpg_buf, &jpg_buf_len);
        
        if (jpeg_converted && jpg_buf) {
            ESP_LOGI(TAG, "JPEG conversion successful, size: %d bytes", jpg_buf_len);
            res = httpd_resp_send(req, (const char *)jpg_buf, jpg_buf_len);
            free(jpg_buf);
        } else {
            ESP_LOGE(TAG, "JPEG compression failed");
            res = ESP_FAIL;
        }
    }

    // Giải phóng frame buffer
    esp_camera_fb_return(fb);
    
    if (res == ESP_OK) {
        ESP_LOGI(TAG, "Photo captured and sent successfully, size: %d bytes", fb_len);
    } else {
        ESP_LOGE(TAG, "Failed to capture/send photo");
    }
    
    return res;
}

// HTTP handler để điều khiển LED
static esp_err_t led_handler(httpd_req_t *req) {
    char buf[100];
    int ret = httpd_req_get_url_query_str(req, buf, sizeof(buf));
    
    if (ret == ESP_OK) {
        char param[32];
        if (httpd_query_key_value(buf, "state", param, sizeof(param)) == ESP_OK) {
            int state = atoi(param);
            led_state = (state == 1);
            gpio_set_level(LED_GPIO, led_state);
            
            const char *resp = led_state ? "Đèn đã BẬT" : "Đèn đã TẮT";
            ESP_LOGI(TAG, "%s", resp);
            httpd_resp_send(req, resp, strlen(resp));
            return ESP_OK;
        }
    }
    
    httpd_resp_send_404(req);
    return ESP_FAIL;
}

// HTTP handler cho favicon (tránh warning)
static esp_err_t favicon_handler(httpd_req_t *req) {
    httpd_resp_set_status(req, "204 No Content");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

// HTTP handler cho Auto Focus
static esp_err_t autofocus_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "Auto Focus triggered by user");
    
    sensor_t *s = esp_camera_sensor_get();
    if (s == NULL) {
        const char *resp = "Camera sensor not found!";
        httpd_resp_send(req, resp, strlen(resp));
        return ESP_FAIL;
    }
    
    if (s->id.PID != OV5640_PID) {
        const char *resp = "Auto Focus chi ho tro OV5640!";
        ESP_LOGW(TAG, "AF requested but camera is not OV5640 (PID: 0x%x)", s->id.PID);
        httpd_resp_send(req, resp, strlen(resp));
        return ESP_OK;
    }
    
    // Trigger single AF cycle
    if (s->set_reg) {
        ESP_LOGI(TAG, "Auto Focus triggered by user");
        
        // Check if AF firmware is ready
        uint8_t fw_status = 0;
        if (s->get_reg) {
            fw_status = s->get_reg(s, 0x3029, 0xFF);
            ESP_LOGI(TAG, "AF firmware status before trigger: 0x%x", fw_status);
        }
        
        // Idle mode first (prepare for AF)
        s->set_reg(s, 0x3022, 0xFF, 0x06);  // AF Idle
        vTaskDelay(pdMS_TO_TICKS(50));
        
        // Single AF mode
        ESP_LOGI(TAG, "Starting Single AF cycle...");
        s->set_reg(s, 0x3022, 0xFF, 0x03);  // Single AF mode
        vTaskDelay(pdMS_TO_TICKS(50));
        s->set_reg(s, 0x3023, 0xFF, 0x01);  // Trigger AF start
        vTaskDelay(pdMS_TO_TICKS(100));     // Delay để AF bắt đầu
        
        // Wait for AF complete (check status register 0x3029)
        int retry = 0;
        uint8_t af_status = 0;
        bool af_success = false;
        
        while (retry < 30) {  // Max 3 seconds (30 x 100ms)
            vTaskDelay(pdMS_TO_TICKS(100));
            if (s->get_reg) {
                af_status = s->get_reg(s, 0x3029, 0xFF);
                
                // 0x10 = AF success, 0x00 = AF busy/idle
                if (af_status == 0x10) {
                    ESP_LOGI(TAG, "Auto Focus SUCCESS! (status: 0x%x)", af_status);
                    af_success = true;
                    break;
                }
                
                // Log progress mỗi 500ms
                if (retry % 5 == 0) {
                    ESP_LOGI(TAG, "AF in progress... status: 0x%x (retry %d/30)", af_status, retry);
                }
            }
            retry++;
        }
        
        if (af_success) {
            const char *resp = "✅ Lay net thanh cong! Hay chup anh ngay.";
            httpd_resp_send(req, resp, strlen(resp));
        } else {
            ESP_LOGW(TAG, "AF timeout or failed after 3s, final status: 0x%x", af_status);
            
            // Kiểm tra nguyên nhân
            if (af_status == 0x00) {
                const char *resp = "⚠️ AF khong phan hoi. Kiem tra: 1) Du sang chua? 2) Khoang cach 30cm-2m? 3) Thu lai.";
                httpd_resp_send(req, resp, strlen(resp));
            } else {
                const char *resp = "⚠️ AF chua hoan thanh (3s timeout). Thu chup anh xem ket qua.";
                httpd_resp_send(req, resp, strlen(resp));
            }
        }
        
        // Return to Idle (không dùng continuous AF nữa)
        vTaskDelay(pdMS_TO_TICKS(100));
        s->set_reg(s, 0x3022, 0xFF, 0x06);  // AF Idle mode
        
    } else {
        const char *resp = "Khong the truy cap AF registers";
        httpd_resp_send(req, resp, strlen(resp));
    }
    
    return ESP_OK;
    return ESP_OK;
}

// Handler đo khoảng cách VL53L0X
static esp_err_t distance_handler(httpd_req_t *req) {
    if (!vl53l0x_initialized) {
        const char *resp = "❌ VL53L0X chua duoc khoi tao!";
        httpd_resp_send(req, resp, strlen(resp));
        return ESP_OK;
    }
    
    ESP_LOGI(TAG, "Distance measurement triggered by user");
    
    // Đo 10 lần và tính trung bình
    const int num_measurements = 10;
    uint32_t total_distance = 0;
    int valid_count = 0;
    int16_t distances[num_measurements];
    
    for (int i = 0; i < num_measurements; i++) {
        int16_t range_mm = vl53l0x_read_range_single();
        
        if (range_mm > 0 && range_mm < 8190) {  // Valid range
            distances[valid_count] = range_mm;
            total_distance += range_mm;
            valid_count++;
            ESP_LOGI(TAG, "Measurement %d: %d mm", i+1, range_mm);
        } else {
            ESP_LOGW(TAG, "Measurement %d failed or out of range: %d mm", i+1, range_mm);
        }
        
        vTaskDelay(pdMS_TO_TICKS(50));  // Delay 50ms giữa các lần đo
    }
    
    if (valid_count == 0) {
        const char *resp = "❌ Khong do duoc khoang cach! Kiem tra module VL53L0X.";
        httpd_resp_send(req, resp, strlen(resp));
        ESP_LOGE(TAG, "All distance measurements failed");
        return ESP_OK;
    }
    
    // Tính khoảng cách trung bình
    uint16_t avg_distance = total_distance / valid_count;
    
    // Tìm min và max
    uint16_t min_dist = distances[0];
    uint16_t max_dist = distances[0];
    for (int i = 1; i < valid_count; i++) {
        if (distances[i] < min_dist) min_dist = distances[i];
        if (distances[i] > max_dist) max_dist = distances[i];
    }
    
    // Tạo response JSON-like
    char response[256];
    snprintf(response, sizeof(response),
             "✅ Khoang cach: %d mm (%.1f cm)\n"
             "Do %d/%d lan thanh cong\n"
             "Min: %d mm | Max: %d mm | Delta: %d mm",
             avg_distance, avg_distance / 10.0f,
             valid_count, num_measurements,
             min_dist, max_dist, max_dist - min_dist);
    
    ESP_LOGI(TAG, "Average distance: %d mm (from %d measurements)", avg_distance, valid_count);
    httpd_resp_send(req, response, strlen(response));
    
    return ESP_OK;
}

// Khởi tạo web server
static void start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.ctrl_port = 32768;
    config.max_uri_handlers = 8;
    config.max_resp_headers = 8;
    config.stack_size = 16384;  // Tăng stack size
    config.max_open_sockets = 7;
    config.max_resp_headers = 8;
    config.backlog_conn = 5;
    config.lru_purge_enable = true;  // Tự động đóng connection cũ
    config.recv_wait_timeout = 30;   // Tăng timeout lên 30s cho ảnh lớn
    config.send_wait_timeout = 30;   // Tăng send timeout lên 30s
    config.send_wait_timeout = 10;

    httpd_uri_t index_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = index_handler,
        .user_ctx = NULL
    };

    httpd_uri_t capture_uri = {
        .uri = "/capture",
        .method = HTTP_GET,
        .handler = capture_handler,
        .user_ctx = NULL
    };

    httpd_uri_t led_uri = {
        .uri = "/led",
        .method = HTTP_GET,
        .handler = led_handler,
        .user_ctx = NULL
    };

    httpd_uri_t autofocus_uri = {
        .uri = "/autofocus",
        .method = HTTP_GET,
        .handler = autofocus_handler,
        .user_ctx = NULL
    };

    httpd_uri_t distance_uri = {
        .uri = "/distance",
        .method = HTTP_GET,
        .handler = distance_handler,
        .user_ctx = NULL
    };

    httpd_uri_t favicon_uri = {
        .uri = "/favicon.ico",
        .method = HTTP_GET,
        .handler = favicon_handler,
        .user_ctx = NULL
    };

    if (httpd_start(&camera_httpd, &config) == ESP_OK) {
        httpd_register_uri_handler(camera_httpd, &index_uri);
        httpd_register_uri_handler(camera_httpd, &capture_uri);
        httpd_register_uri_handler(camera_httpd, &led_uri);
        httpd_register_uri_handler(camera_httpd, &autofocus_uri);
        httpd_register_uri_handler(camera_httpd, &distance_uri);
        httpd_register_uri_handler(camera_httpd, &favicon_uri);
        ESP_LOGI(TAG, "Web server started - Capture + Auto Focus + Distance Sensor");
    }
}

// Event handler cho WiFi
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                                int32_t event_id, void *event_data) {
    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t *event = (wifi_event_ap_staconnected_t *)event_data;
        ESP_LOGI(TAG, "Station " MACSTR " joined, AID=%d",
                 MAC2STR(event->mac), event->aid);
    } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t *event = (wifi_event_ap_stadisconnected_t *)event_data;
        ESP_LOGI(TAG, "Station " MACSTR " left, AID=%d",
                 MAC2STR(event->mac), event->aid);
    }
}

// Khởi tạo WiFi AP
static void wifi_init_softap(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = WIFI_SSID,
            .ssid_len = strlen(WIFI_SSID),
            .channel = WIFI_CHANNEL,
            .password = WIFI_PASS,
            .max_connection = MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .required = false,
            },
        },
    };

    if (strlen(WIFI_PASS) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi AP started. SSID:%s password:%s channel:%d",
             WIFI_SSID, WIFI_PASS, WIFI_CHANNEL);
}

void app_main(void) {
    // Khởi tạo NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Khởi tạo GPIO cho LED
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << LED_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(LED_GPIO, 0);

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "ESP32-S3 Camera WiFi Streaming Started");
    ESP_LOGI(TAG, "========================================");

    // Khởi tạo WiFi AP
    wifi_init_softap();

    // Khởi tạo camera TRƯỚC
    if (init_camera() != ESP_OK) {
        ESP_LOGE(TAG, "Camera initialization failed!");
        return;
    }

    // *** VL53L0X DISABLED - Không tìm thấy thiết bị trên I2C bus ***
    // Cần kiểm tra phần cứng:
    // 1. VL53L0X có được cấp nguồn 3.3V không?
    // 2. Dây SDA/SCL có đấu đúng GPIO21/GPIO47 không?
    // 3. Module VL53L0X có hoạt động không? (thử multimeter đo điện áp)
    // 4. Có pull-up resistor 4.7kΩ trên SDA/SCL không? (một số module thiếu)
    //
    // Uncomment code bên dưới khi đã kiểm tra phần cứng:
    /*
    ESP_LOGI(TAG, "Initializing VL53L0X distance sensor (GPIO14=XSHUT, GPIO47=SCL, GPIO21=SDA)...");
    
    if (init_vl53l0x_gpio() != ESP_OK) {
        ESP_LOGW(TAG, "⚠️ VL53L0X GPIO init failed");
    } else {
        vTaskDelay(pdMS_TO_TICKS(100));
        
        if (init_i2c() == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(50));
            
            if (init_vl53l0x() == ESP_OK) {
                ESP_LOGI(TAG, "✅ VL53L0X ready! Distance range: 30mm - 2000mm");
            } else {
                ESP_LOGW(TAG, "⚠️ VL53L0X firmware init failed - distance measurement disabled");
            }
        } else {
            ESP_LOGW(TAG, "⚠️ I2C init failed - distance measurement disabled");
        }
    }
    */
    ESP_LOGW(TAG, "⚠️ VL53L0X disabled - Check hardware wiring first!");

    // Khởi động web server
    start_webserver();

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "Truy cập: http://192.168.4.1");
    ESP_LOGI(TAG, "WiFi SSID: %s", WIFI_SSID);
    ESP_LOGI(TAG, "WiFi Password: %s", WIFI_PASS);
    ESP_LOGI(TAG, "========================================");
}
