# ESP32-S3 HID Bridge for iPhone & iPad

Turn an **ESP32-S3** into a hardware input & multitouch experimentation bridge—reading USB keyboards/mice on the host side and driving BLE HID touch gestures on iOS/iPadOS with live SSD1306 OLED feedback.

## What's Inside

- **USB Host KBM Reader (`usb_kbm_oled.ino`)**: Captures USB keyboard & mouse events (direct or hub) via `EspUsbHost`, protects shared state with a `portMUX` critical section, and streams live counters/coordinates to OLED & Serial.
- **BLE 2-Finger Touch Test (`ble_touch_2f_test.ino`)**: Advertises a BLE HID digitizer (`0..10000` logical space) and runs BOOT-button-triggered swipe & pinch-zoom routines against iPhone/iPad.
- **PC-to-iPhone 5-Finger Bridge (`pc_serial_ble_touch5.ino`)**: Parses framed `0xA5` + XOR-checksum Serial packets from a PC into up to 5 simultaneous BLE touch contacts, with delta-only notifications and a `500ms` failsafe auto-release.

## Wiring (SSD1306 I2C)

| Pin | ESP32-S3 |
| --- | --- |
| `VCC` | `3V3` |
| `GND` | `GND` |
| `SDA` | `GPIO8` |
| `SCL` | `GPIO9` |

## Stack & Status

- **Board / Core**: ESP32-S3 (Arduino-ESP32 `3.3.10` noted in USB sketch)
- **Libraries**: `EspUsbHost`, `U8g2`, ESP32 `BLEDevice` / `BLEHIDDevice`
- **Status**: WIP / Hardware prototyping (next step: wiring USB Host KBM input directly into the BLE HID output pipeline) 
