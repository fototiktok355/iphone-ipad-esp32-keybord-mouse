// Bluetooth (BLE) iki parmak dokunma testi + SSD1306 ekran - ESP32-S3
// Ekran: VCC->3V3, GND->GND, SDA->GPIO8, SCL->GPIO9
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <Wire.h>
#include <U8g2lib.h>

#define BTN 0   // karttaki BOOT dugmesi

#define FINGER \
  0x05,0x0D, 0x09,0x22, 0xA1,0x02, \
  0x09,0x42, 0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x01, 0x81,0x02, \
  0x95,0x07, 0x81,0x03, \
  0x09,0x51, 0x25,0x7F, 0x75,0x08, 0x95,0x01, 0x81,0x02, \
  0x05,0x01, 0x26,0x10,0x27, 0x75,0x10, 0x09,0x30, 0x81,0x02, \
  0x09,0x31, 0x81,0x02, \
  0xC0

static uint8_t desc[] = {
  0x05,0x0D, 0x09,0x04, 0xA1,0x01, 0x85,0x01,
  FINGER,
  FINGER,
  0x05,0x0D, 0x09,0x54, 0x15,0x00, 0x25,0x02, 0x75,0x08, 0x95,0x01, 0x81,0x02,
  0x09,0x55, 0xB1,0x02,
  0xC0
};

struct __attribute__((packed)) Finger { uint8_t tip; uint8_t id; uint16_t x; uint16_t y; };
struct __attribute__((packed)) Report { Finger f[2]; uint8_t count; };

U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
BLECharacteristic *input;
volatile bool connected = false;
volatile bool changed = true;

void show(const char *a, const char *b) {
  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tr);
  oled.drawStr(0, 14, "ESP32 dokunma testi");
  oled.drawStr(0, 36, a);
  oled.drawStr(0, 52, b);
  oled.sendBuffer();
  Serial.printf("%s | %s\n", a, b);
}

class Callbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { connected = true; changed = true; }
  void onDisconnect(BLEServer *) override {
    connected = false; changed = true;
    BLEDevice::startAdvertising();
  }
};

// koordinatlar 0..10000
void frame(bool down, uint8_t n, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  Report r = {};
  r.f[0] = { (uint8_t)down, 0, x0, y0 };
  if (n == 2) r.f[1] = { (uint8_t)down, 1, x1, y1 };
  r.count = n;
  input->setValue((uint8_t *)&r, sizeof(r));
  input->notify();
  delay(20);
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN, INPUT_PULLUP);
  Wire.begin(8, 9);
  oled.begin();

  BLEDevice::init("ESP32 Dokunmatik");
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new Callbacks());

  BLEHIDDevice *hid = new BLEHIDDevice(server);
  input = hid->inputReport(1);
  BLECharacteristic *feature = hid->featureReport(1);
  uint8_t maxContacts = 2;
  feature->setValue(&maxContacts, 1);
  hid->manufacturer()->setValue("DIY");
  hid->pnp(0x02, 0x303A, 0x4001, 0x0100);
  hid->hidInfo(0x00, 0x01);
  hid->reportMap(desc, sizeof(desc));
  hid->startServices();
  hid->setBatteryLevel(100);

  BLESecurity *sec = new BLESecurity();
  sec->setAuthenticationMode(ESP_LE_AUTH_BOND);
  sec->setCapability(ESP_IO_CAP_NONE);
  sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);

  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->setAppearance(0x03C0);
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->start();
}

void loop() {
  if (changed) {
    changed = false;
    if (connected) show("Telefon bagli", "Test icin BOOT bas");
    else show("Baglanti bekleniyor", "iPhone > Bluetooth");
  }
  if (digitalRead(BTN) != LOW) { delay(10); return; }
  while (digitalRead(BTN) == LOW) delay(10);
  if (!connected) { show("Once telefonu", "eslestirin"); return; }

  show("2 sn sonra", "basliyor...");
  delay(2000);

  show("Test 1", "tek parmak kaydirma");
  for (int i = 0; i <= 30; i++) frame(true, 1, 8000 - i * 200, 5000, 0, 0);
  frame(false, 1, 2000, 5000, 0, 0);
  delay(3000);

  show("Test 2", "iki parmak zoom");
  for (int i = 0; i <= 40; i++) frame(true, 2, 4500 - i * 70, 5000, 5500 + i * 70, 5000);
  frame(false, 2, 1700, 5000, 8300, 5000);
  delay(1000);
  changed = true;
}
