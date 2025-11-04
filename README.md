# ESP32-S3-N16R8 Camera WiFi Streaming

A complete ESP32-S3 camera streaming solution with WiFi AP mode and web-based LED control.

## Features

- 📷 Real-time JPEG camera streaming
- 📡 WiFi Access Point (no router needed)
- 🌐 Beautiful responsive web interface
- 💡 LED flash control via web
- 📱 Works on PC, phone, tablet
- ⚡ VGA resolution (640x480) @ ~20fps

## Quick Start

1. **Set target:**
   ```bash
   idf.py set-target esp32s3
   ```

2. **Build and flash:**
   ```bash
   idf.py build
   idf.py -p COM3 flash monitor
   ```

3. **Connect:**
   - WiFi SSID: `ESP32-CAM-S3`
   - Password: `12345678`
   - Open browser: `http://192.168.4.1`

## Hardware Requirements

- ESP32-S3-N16R8 (16MB Flash, 8MB PSRAM)
- OV2640/OV5640 Camera Module
- USB cable for programming

## Camera Pinout

| Camera | GPIO | Camera | GPIO |
|--------|------|--------|------|
| D0     | 11   | D4     | 12   |
| D1     | 9    | D5     | 18   |
| D2     | 8    | D6     | 17   |
| D3     | 10   | D7     | 16   |
| XCLK   | 15   | SDA    | 4    |
| PCLK   | 13   | SCL    | 5    |
| VSYNC  | 6    | LED    | 48   |
| HREF   | 7    |        |      |

**Note:** Adjust pins in `main/hello_world_main.c` if your module differs.

## Configuration

Edit in `main/hello_world_main.c`:

```c
#define WIFI_SSID      "YourSSID"     // Change WiFi name
#define WIFI_PASS      "YourPassword" // Change password
#define LED_GPIO       GPIO_NUM_48    // LED pin
```

For camera settings:
```c
config.frame_size = FRAMESIZE_VGA;  // QVGA, VGA, SVGA, HD, UXGA
config.jpeg_quality = 12;            // 10-63 (lower = better)
```

## Web Interface

The web interface includes:
- Live camera stream
- LED flash on/off button
- Connection status
- WiFi credentials display
- Responsive design for mobile

## Troubleshooting

### Camera Init Failed
- Check camera module connection
- Verify GPIO pins match your hardware
- Try pressing RST button

### WiFi Connection Issues
- Password must be 8+ characters
- Forget old WiFi and reconnect
- Check serial monitor for errors

### Stream Lag
- Reduce frame size to QVGA
- Increase jpeg_quality value
- Move closer to ESP32

### Out of Memory
- Enable PSRAM in menuconfig
- Reduce frame size
- Set `fb_count = 1`

## Advanced Features

### Custom Authentication
Add HTTP basic auth to protect access

### Save Photos
Add SD card support and capture endpoint

### Motor Control
Add servo/motor control endpoints similar to LED

### Dual Camera
ESP32-S3 supports 2 cameras on different GPIOs

## Performance

- Frame rate: 15-25 fps (VGA)
- Latency: 200-300ms
- WiFi range: 10-30m
- Power: ~500mA (streaming + LED)

## Documentation

- [Vietnamese Guide](HUONG_DAN.md) - Hướng dẫn chi tiết tiếng Việt
- [ESP-IDF Docs](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/)

## Project Structure

```
├── CMakeLists.txt              # Project build config
├── sdkconfig.defaults          # Default configuration
├── main/
│   ├── CMakeLists.txt         # Component config
│   └── hello_world_main.c     # Main application
├── HUONG_DAN.md               # Vietnamese guide
└── README.md                  # This file
```

## Requirements

- ESP-IDF v5.0 or later
- Python 3.6+
- USB driver for your board

## License

Free to use for educational and commercial purposes.

## Support

For issues and questions:
- Check serial monitor: `idf.py monitor`
- ESP32 Forum: https://esp32.com/
- ESP-IDF Issues: https://github.com/espressif/esp-idf/issues

---

**Made with ❤️ for ESP32-S3**

