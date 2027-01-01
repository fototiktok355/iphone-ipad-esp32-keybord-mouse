// PC (COM portu) -> ESP32-S3 -> Bluetooth dokunma -> iPhone
// Paket: A5, adet(0..5), adet x [id, basili, x16, y16], saglama(XOR, adet dahil)
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <Wire.h>
#include <U8g2lib.h>

U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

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
  FINGER, FINGER, FINGER, FINGER, FINGER,
  0x05,0x0D, 0x09,0x54, 0x15,0x00, 0x25,0x05, 0x75,0x08, 0x95,0x01, 0x81,0x02,
  0x09,0x55, 0xB1,0x02,
  0xC0
};

BLECharacteristic *input;
volatile bool connected = false, changed = true;
uint8_t report[31];       // 5 parmak x 6 bayt + adet
uint8_t buf[32], need = 0, got = 0;
uint8_t state = 0;        // 0: A5 bekle, 1: adet, 2: veri+saglama
uint32_t lastPacket = 0;
bool anyDown = false;

class Callbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { connected = true; changed = true; }
  void onDisconnect(BLEServer *) override {
    connected = false; changed = true;
    BLEDevice::startAdvertising();
  }
};

void sendReport() {
  if (!connected) return;
  input->setValue(report, sizeof(report));
  input->notify();
}

void apply(const uint8_t *data, uint8_t n) {
  uint8_t old[sizeof(report)];
  memcpy(old, report, sizeof(report));
  memset(report, 0, sizeof(report));
  anyDown = false;
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t *p = data + i * 6;
    report[i * 6] = p[1] & 1;          // basili
    report[i * 6 + 1] = p[0];          // id
    memcpy(report + i * 6 + 2, p + 2, 4);
    if (p[1] & 1) anyDown = true;
  }
  report[30] = n;
  if (memcmp(old, report, sizeof(report))) sendReport();  // yalnizca degisince
}

void feed(uint8_t c) {
  if (state == 0) { if (c == 0xA5) state = 1; return; }
  if (state == 1) {
    if (c > 5) { state = 0; return; }
    buf[0] = c; got = 1; need = 1 + c * 6 + 1; state = 2; return;
  }
  buf[got++] = c;
  if (got < need) return;
  state = 0;
  uint8_t x = 0;
  for (uint8_t i = 0; i < need - 1; i++) x ^= buf[i];
  if (x != buf[need - 1]) return;
  lastPacket = millis();
  apply(buf + 1, buf[0]);
}

void releaseAll() {
  for (uint8_t i = 0; i < 5; i++) report[i * 6] = 0;
  anyDown = false;
  sendReport();
}

void show(const char *a, const char *b) {
  oled.clearBuffer();
  oled.setFont(u8g2_font_7x14_tf);
  oled.drawStr(0, 20, a);
  oled.drawStr(0, 44, b);
  oled.sendBuffer();
}

void setup() {
  Serial.setRxBufferSize(512);
  Serial.begin(115200);
  Wire.begin(8, 9);
  oled.begin();

  BLEDevice::init("ESP32 Dokunma 5");
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new Callbacks());
  BLEHIDDevice *hid = new BLEHIDDevice(server);
  input = hid->inputReport(1);
  BLECharacteristic *feature = hid->featureReport(1);
  uint8_t maxContacts = 5;
  feature->setValue(&maxContacts, 1);
  hid->manufacturer()->setValue("DIY");
  hid->pnp(0x02, 0x303A, 0x4005, 0x0100);
  hid->hidInfo(0x00, 0x01);
  hid->reportMap(desc, sizeof(desc));
  hid->startServices();
  hid->setBatteryLevel(100);

  BLESecurity *sec = new BLESecurity();
  sec->setAuthenticationMode(ESP_LE_AUTH_BOND);
  sec->setCapability(ESP_IO_CAP_NONE);

  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->setAppearance(0x03C0);
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->start();
}

void loop() {
  while (Serial.available()) feed(Serial.read());
  if (anyDown && millis() - lastPacket > 500) releaseAll();  // PC koparsa birak
  if (changed) {
    changed = false;
    show(connected ? "iPhone bagli" : "Bekliyor...", "PC koprusu");
  }
  delay(1);
}
