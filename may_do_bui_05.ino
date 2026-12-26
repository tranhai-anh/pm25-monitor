// MAY DO BUI 05: mat WiFi thi tu luu, co WiFi thi gui bu len ThingSpeak
#include <WiFi.h>
#include <LittleFS.h>
#include <time.h>
#include <PMS.h>
#include "DHT.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>


const char* ssid = "TEN_WIFI_NHA";
const char* password = "MAT_KHAU_WIFI";
unsigned long channelNumber = 123456;
const char* writeAPIKey = "WRITE_API_KEY";


#define PMS_RX    16
#define DHTPIN    17
#define DHTTYPE   DHT11
#define GAS_PIN   35
#define LED_PIN   4
#define OLED_SDA  21
#define OLED_SCL  22

#define PM25_ALERT 35
#define GAS_SACH   0
#define GAS_XAU    3000
#define GAS_ALERT  30

#define FILE_SO   "/so.csv"     // so chua gui
#define FILE_VT   "/vitri.txt"  // da gui toi dau trong file
#define MOI_LAN   60            // moi lan gui toi da 60 so

DHT dht(DHTPIN, DHTTYPE);
PMS pms(Serial2);
PMS::DATA pmsData;
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool oledOk = false, luuOk = false;

uint16_t pm1 = 0, pm25 = 0, pm10 = 0;
float temperature = NAN, humidity = NAN;
int gasGoc = 0, gas = 0;
bool pmsOk = false;
unsigned long lastPmsMs = 0, lastDhtMs = 0, lastInMs = 0;
unsigned long lastLuuMs = 0, lastGuiMs = 0, lastWifiMs = 0;

float sPm1 = 0, sPm25 = 0, sPm10 = 0, sT = 0, sH = 0, sGas = 0;
int nPm = 0, nDht = 0, nGas = 0;
int choGui = 0;                 // con bao nhieu so chua gui

bool coGio() { return time(nullptr) > 1700000000; }

int aqiFromPm25(float c) {
  const float bpLo[] = {0.0, 9.1, 35.5, 55.5, 125.5, 225.5};
  const float bpHi[] = {9.0, 35.4, 55.4, 125.4, 225.4, 325.4};
  const int   iLo[]  = {0, 51, 101, 151, 201, 301};
  const int   iHi[]  = {50, 100, 150, 200, 300, 500};
  c = floor(c * 10) / 10.0;
  for (int i = 0; i < 6; i++) {
    if (c <= bpHi[i] + 0.05) {
      return (int)((iHi[i] - iLo[i]) / (bpHi[i] - bpLo[i]) * (c - bpLo[i]) + iLo[i] + 0.5);
    }
  }
  return 500;
}

// ---------- LUU SO VAO BO NHO ----------
size_t docViTri() {
  if (!LittleFS.exists(FILE_VT)) return 0;
  File f = LittleFS.open(FILE_VT, "r");
  if (!f) return 0;
  size_t v = f.parseInt();
  f.close();
  return v;
}

void demChoGui() {
  choGui = 0;
  if (!LittleFS.exists(FILE_SO)) return;
  File f = LittleFS.open(FILE_SO, "r");
  if (!f) return;
  f.seek(docViTri());
  while (f.available()) {
    if (f.read() == '\n') choGui++;
  }
  f.close();
}

void luuMotSo() {
  if (!luuOk) return;
  if (!coGio()) {
    Serial.println(">> Chua biet gio, chua luu duoc (can WiFi 1 lan sau khi bat may)");
    return;
  }
  float tb[7] = {NAN, NAN, NAN, NAN, NAN, NAN, NAN};
  if (nDht > 0) { tb[0] = sT / nDht; tb[1] = sH / nDht; }
  if (nGas > 0) tb[2] = sGas / nGas;
  if (nPm > 0) {
    tb[3] = sPm1 / nPm; tb[4] = sPm25 / nPm; tb[5] = sPm10 / nPm;
    tb[6] = aqiFromPm25(tb[4]);
  }
  File f = LittleFS.open(FILE_SO, "a");
  if (!f) { Serial.println(">> Khong ghi duoc bo nho"); return; }
  f.printf("%lu", (unsigned long)time(nullptr));
  for (int i = 0; i < 7; i++) f.printf(",%.2f", tb[i]);
  f.print("\n");
  f.close();
  choGui++;
}

// ---------- GUI LEN THINGSPEAK ----------
void guiBu() {
  if (choGui == 0 || !LittleFS.exists(FILE_SO)) return;
  File f = LittleFS.open(FILE_SO, "r");
  if (!f) return;
  f.seek(docViTri());

  String body;
  body.reserve(12000);
  body = "{\"write_api_key\":\"";
  body += writeAPIKey;
  body += "\",\"updates\":[";
  int n = 0, daDoc = 0;
  while (f.available() && daDoc < MOI_LAN) {
    String dong = f.readStringUntil('\n');
    daDoc++;
    int p = dong.indexOf(',');
    if (p < 0) continue;
    time_t luc = (time_t)strtoul(dong.substring(0, p).c_str(), nullptr, 10);
    struct tm g;
    gmtime_r(&luc, &g);
    char gio[32];
    strftime(gio, sizeof(gio), "%Y-%m-%d %H:%M:%S +0000", &g);
    if (n > 0) body += ",";
    body += "{\"created_at\":\"";
    body += gio;
    body += "\"";
    for (int i = 1; i <= 7; i++) {
      int q = dong.indexOf(',', p + 1);
      String v = dong.substring(p + 1, q < 0 ? dong.length() : q);
      v.trim();
      if (v.length() > 0 && v != "nan") {
        body += ",\"field";
        body += i;
        body += "\":";
        body += v;
      }
      if (q < 0) break;
      p = q;
    }
    body += "}";
    n++;
  }
  size_t viTriMoi = f.position();
  bool het = !f.available();
  f.close();
  body += "]}";

  int ma = 0;
  if (n > 0) {
    WiFiClient client;
    if (!client.connect("api.thingspeak.com", 80, 5000)) {
      Serial.println(">> Khong noi duoc ThingSpeak, lat thu lai");
      return;
    }
    client.printf("POST /channels/%lu/bulk_update.json HTTP/1.1\r\n", channelNumber);
    client.print("Host: api.thingspeak.com\r\nContent-Type: application/json\r\nConnection: close\r\n");
    client.printf("Content-Length: %u\r\n\r\n", (unsigned)body.length());
    client.print(body);
    unsigned long t0 = millis();
    while (!client.available() && client.connected() && millis() - t0 < 8000) delay(10);
    String dau = client.readStringUntil('\n');   // vi du: HTTP/1.1 202 Accepted
    client.stop();
    int c = dau.indexOf(' ');
    if (c > 0) ma = dau.substring(c + 1, c + 4).toInt();
    if (ma < 200 || ma > 299) {
      Serial.printf(">> Loi ThingSpeak: %d, giu so lai de gui sau\n", ma);
      return;
    }
  }

  if (het) {
    LittleFS.remove(FILE_SO);
    LittleFS.remove(FILE_VT);
    choGui = 0;
  } else {
    File v = LittleFS.open(FILE_VT, "w");
    if (v) { v.print((unsigned long)viTriMoi); v.close(); }
    choGui -= daDoc;
    if (choGui < 0) choGui = 0;
  }
  Serial.printf(">> Da gui %d so, con cho %d\n", n, choGui);
}

// ---------- MAN HINH ----------
void veManHinh(bool alert) {
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print("PM2.5 ug/m3");
  oled.setCursor(80, 0);
  oled.print(WiFi.status() == WL_CONNECTED ? "WiFi OK" : "No WiFi");

  oled.setTextSize(3);
  oled.setCursor(0, 13);
  if (pmsOk) oled.print(pm25);
  else oled.print("--");

  oled.setTextSize(1);
  oled.setCursor(68, 13);
  oled.print("AQI ");
  if (pmsOk) oled.print(aqiFromPm25(pm25));
  else oled.print("--");
  if (alert) {
    oled.setCursor(68, 26);
    oled.print("WARNING!");
  }

  oled.setCursor(0, 42);
  oled.print("T ");
  if (isnan(temperature)) oled.print("--");
  else oled.print(temperature, 1);
  oled.print("C   H ");
  if (isnan(humidity)) oled.print("--");
  else oled.print(humidity, 0);
  oled.print("%");

  oled.setCursor(0, 55);
  oled.print("Gas ");
  oled.print(gas);
  oled.print("%");
  oled.setCursor(68, 55);
  if (!coGio()) oled.print("No clock");
  else { oled.print("Saved "); oled.print(choGui); }
  oled.display();
}

void setup() {
  Serial.begin(115200);
  Serial2.setRxBufferSize(1024);
  Serial2.begin(9600, SERIAL_8N1, PMS_RX, -1);
  pinMode(LED_PIN, OUTPUT);
  analogReadResolution(12);
  dht.begin();

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.beginTransmission(0x3C);
  if (Wire.endTransmission() == 0) oledOk = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  Serial.println(oledOk ? "Man hinh OK" : "KHONG THAY MAN HINH");

  luuOk = LittleFS.begin(true);
  Serial.println(luuOk ? "Bo nho OK" : "LOI BO NHO");
  if (luuOk) demChoGui();
  veManHinh(false);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  configTime(0, 0, "pool.ntp.org", "time.google.com");
}

void loop() {
  unsigned long now = millis();

  // 1. Bui
  while (Serial2.available()) {
    if (pms.read(pmsData)) {
      pm1  = pmsData.PM_AE_UG_1_0;
      pm25 = pmsData.PM_AE_UG_2_5;
      pm10 = pmsData.PM_AE_UG_10_0;
      sPm1 += pm1; sPm25 += pm25; sPm10 += pm10;
      nPm++;
      pmsOk = true;
      lastPmsMs = now;
    }
  }
  if (pmsOk && now - lastPmsMs > 20000) pmsOk = false;

  // 2. Nhiet do, do am
  if (now - lastDhtMs >= 2000) {
    lastDhtMs = now;
    temperature = dht.readTemperature();
    humidity = dht.readHumidity();
    if (!isnan(temperature) && !isnan(humidity)) {
      sT += temperature; sH += humidity;
      nDht++;
    }
  }

  // 3. Gas, canh bao, man hinh, may tinh
  if (now - lastInMs >= 2000) {
    lastInMs = now;
    gasGoc = analogRead(GAS_PIN);
    gas = constrain(map(gasGoc, GAS_SACH, GAS_XAU, 0, 100), 0, 100);
    sGas += gas;
    nGas++;
    bool alert = (pmsOk && pm25 >= PM25_ALERT) || gas > GAS_ALERT;
    digitalWrite(LED_PIN, alert ? HIGH : LOW);
    veManHinh(alert);
    if (!pmsOk) Serial.print("(cho cam bien bui) ");
    Serial.printf("PM2.5=%u AQI=%d | T=%.1f H=%.0f | Gas %d%% | WiFi %s | Dang luu %d\n",
                  pm25, aqiFromPm25(pm25), temperature, humidity, gas,
                  WiFi.status() == WL_CONNECTED ? "OK" : "chua", choGui);
  }

  // 4. Moi 60 giay luu mot so trung binh
  if (now - lastLuuMs >= 60000) {
    lastLuuMs = now;
    luuMotSo();
    sPm1 = 0; sPm25 = 0; sPm10 = 0; sT = 0; sH = 0; sGas = 0;
    nPm = 0; nDht = 0; nGas = 0;
  }

  // 5. Co WiFi thi gui, mat WiFi thi noi lai
  if (WiFi.status() == WL_CONNECTED) {
    if (choGui > 0 && now - lastGuiMs >= 20000) {
      lastGuiMs = now;
      guiBu();
    }
  } else if (now - lastWifiMs >= 60000) {
    lastWifiMs = now;
    WiFi.disconnect();
    WiFi.begin(ssid, password);
  }
}
