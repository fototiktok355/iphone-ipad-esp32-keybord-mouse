// Klavye + fare okuma testi - ESP32-S3 USB portu (dogrudan veya coklayici)
// OLED: VCC->3V3, GND->GND, SDA->GPIO8, SCL->GPIO9
// Gerekli: esp32 karti 3.3.10, EspUsbHost ve U8g2 kutuphaneleri
#include <EspUsbHost.h>
#include <Wire.h>
#include <U8g2lib.h>

U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
EspUsbHost usb;

// USB geri cagirmalari ayri gorevde calisir; paylasilan veri kilitle korunur
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
struct State {
  uint32_t keyEvents = 0, mouseEvents = 0;
  uint8_t key = 0;
  char keyChar = ' ';
  int32_t x = 0, y = 0;
  uint16_t buttons = 0;
} state;

void setup() {
  Serial.begin(115200);
  Wire.begin(8, 9);
  oled.begin();
  oled.setFont(u8g2_font_6x12_tf);

  usb.onDeviceConnected([](const EspUsbHostDeviceInfo &d) {
    Serial.printf("Takildi: %04x:%04x %s\n", d.vid, d.pid, d.isHub ? "(coklayici)" : "");
  });
  usb.onKeyboard([](const EspUsbHostKeyboardEvent &e) {
    if (!e.pressed) return;
    portENTER_CRITICAL(&lock);
    state.keyEvents++;
    state.key = e.keycode;
    state.keyChar = (e.ascii > 32 && e.ascii < 127) ? e.ascii : ' ';
    portEXIT_CRITICAL(&lock);
  });
  usb.onMouse([](const EspUsbHostMouseEvent &e) {
    portENTER_CRITICAL(&lock);
    state.mouseEvents++;
    state.x += e.x;
    state.y += e.y;
    state.buttons = e.buttonCount ? e.buttonMask : e.buttons;
    portEXIT_CRITICAL(&lock);
  });

  if (!usb.begin()) Serial.printf("USB baslamadi: %s\n", usb.lastErrorName());
}

void loop() {
  static uint32_t last = 0;
  if (millis() - last < 100) { delay(5); return; }
  last = millis();

  portENTER_CRITICAL(&lock);
  State s = state;
  portEXIT_CRITICAL(&lock);

  char line[32];
  oled.clearBuffer();
  snprintf(line, sizeof(line), "Klavye: %lu", (unsigned long)s.keyEvents);
  oled.drawStr(0, 10, line);
  snprintf(line, sizeof(line), "Tus: %c (kod %u)", s.keyChar, s.key);
  oled.drawStr(0, 24, line);
  snprintf(line, sizeof(line), "Fare: %lu", (unsigned long)s.mouseEvents);
  oled.drawStr(0, 38, line);
  snprintf(line, sizeof(line), "X:%ld Y:%ld", (long)s.x, (long)s.y);
  oled.drawStr(0, 50, line);
  snprintf(line, sizeof(line), "Dugme: %u", s.buttons);
  oled.drawStr(0, 62, line);
  oled.sendBuffer();

  static uint32_t printedK = 0, printedM = 0;
  if (s.keyEvents != printedK || s.mouseEvents != printedM) {
    printedK = s.keyEvents;
    printedM = s.mouseEvents;
    Serial.printf("klavye=%lu tus=%u fare=%lu x=%ld y=%ld dugme=%u\n", (unsigned long)s.keyEvents,
                  s.key, (unsigned long)s.mouseEvents, (long)s.x, (long)s.y, s.buttons);
  }
}
