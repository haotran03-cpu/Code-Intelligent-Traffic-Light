/* =====================================================================
 *  De tai 1 - ESP32: giam sat va dieu khien nga tu qua Blynk
 *
 *  So do chan:
 *    Uno D1 (TX) --1k--+--> ESP32 GPIO16 (RX2)      chia ap 5V -> 3.3V
 *                      +--1k--1k-- GND
 *    ESP32 GPIO17 (TX2) ------> Uno A2              lenh tu app
 *    GND ESP32 noi GND Uno
 *
 *  Ban tin tu Uno (9600 baud): #S,<TRANG_THAI>  #E,<huong>,<id>  #X
 *  Lenh gui xuong Uno: N (uu tien Bac-Nam), E (uu tien Dong-Tay), X (huy)
 *
 *  Datastream Blynk:
 *    V0 LED Bac-Nam xanh, V1 LED Dong-Tay xanh, V2 dem nguoc,
 *    V3 Terminal, V4 nut uu tien BN, V5 nut uu tien DT, V6 nut huy,
 *    V7 trang thai dang chu
 *  Event (tuy chon): "xe_cap_cuu"
 * ===================================================================== */

#define BLYNK_TEMPLATE_ID   "TMPL6bwiKb4EE"
#define BLYNK_TEMPLATE_NAME "Smart Traffic Light"
#include "secrets.h"
#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <time.h>

// ---------- Cau hinh ----------
char ssid[] = WIFI_SSID;
char pass[] = WIFI_PASS;

const int UNO_RX = 16;        // <- Uno D1
const int UNO_TX = 17;        // -> Uno A2

// Thoi gian cac pha, phai khop voi TABLE trong code Uno
const unsigned long T_GREEN = 10000, T_YELLOW = 3000, T_ALLRED = 2000;

BlynkTimer     timer;
WidgetTerminal terminal(V3);

char    state[20] = "UNKNOWN";
unsigned long tState = 0;
uint8_t emgDir = 0;                   // 0: Bac-Nam, 1: Dong-Tay
unsigned long lastTry = 0, lastCmd = 0;

char    line[80];
uint8_t len = 0;

// ---------- Nhat ky ----------
void logTerminal(const char* msg) {
  char ts[12];
  time_t t = time(nullptr);
  if (t > 1700000000) { struct tm tmv; localtime_r(&t, &tmv); strftime(ts, sizeof(ts), "%H:%M:%S", &tmv); }
  else snprintf(ts, sizeof(ts), "%lus", millis() / 1000);
  Serial.printf("[%s] %s\n", ts, msg);
  if (!Blynk.connected()) return;
  terminal.print("["); terminal.print(ts); terminal.print("] ");
  terminal.println(msg);
  terminal.flush();
}

// ---------- Trang thai den ----------
unsigned long durationOf(const char* s) {
  if (!strcmp(s, "NS_GREEN") || !strcmp(s, "EW_GREEN")) return T_GREEN;
  if (strstr(s, "YELLOW")) return T_YELLOW;
  if (strstr(s, "ALL_RED")) return T_ALLRED;
  return 0;
}

const char* stateText() {
  if (!strcmp(state, "NS_GREEN"))  return "BN Xanh - DT Do";
  if (!strcmp(state, "NS_YELLOW")) return "BN Vang - DT Do";
  if (!strcmp(state, "EW_GREEN"))  return "BN Do - DT Xanh";
  if (!strcmp(state, "EW_YELLOW")) return "BN Do - DT Vang";
  if (strstr(state, "ALL_RED"))    return "Do toan phan";
  if (!strcmp(state, "EMG_GREEN")) return emgDir ? "UU TIEN Dong-Tay" : "UU TIEN Bac-Nam";
  return "Chua co du lieu";
}

void pushTraffic() {
  bool emg = !strcmp(state, "EMG_GREEN");
  bool nsGreen = !strcmp(state, "NS_GREEN") || (emg && emgDir == 0);
  bool ewGreen = !strcmp(state, "EW_GREEN") || (emg && emgDir == 1);

  long remain = 0;
  unsigned long d = durationOf(state);
  if (d) {
    long ms = (long)d - (long)(millis() - tState);
    remain = ms > 0 ? (ms + 999) / 1000 : 0;
  }

  if (!Blynk.connected()) return;
  Blynk.virtualWrite(V0, nsGreen ? 255 : 0);
  Blynk.virtualWrite(V1, ewGreen ? 255 : 0);
  Blynk.virtualWrite(V2, remain);
  Blynk.virtualWrite(V7, stateText());
}

// ---------- Doc ban tin tu Uno ----------
void handleUnoLine(const char* s) {
  if (s[0] != '#') return;

  if (!strncmp(s, "#S,", 3)) {
    strncpy(state, s + 3, sizeof(state) - 1);
    state[sizeof(state) - 1] = 0;
    tState = millis();
    pushTraffic();
  }
  else if (!strncmp(s, "#E,", 3)) {
    int dir = -1, id = -1;
    if (sscanf(s + 3, "%d,%d", &dir, &id) != 2) return;
    emgDir = (dir == 1) ? 1 : 0;
    char msg[64];
    if (id == 0)
      snprintf(msg, sizeof(msg), "[THU CONG] Uu tien %s", emgDir ? "Dong-Tay" : "Bac-Nam");
    else
      snprintf(msg, sizeof(msg), "[XE CAP CUU] #%d -> uu tien %s", id, emgDir ? "Dong-Tay" : "Bac-Nam");
    logTerminal(msg);
    if (Blynk.connected()) Blynk.logEvent("xe_cap_cuu", msg);
  }
  else if (!strcmp(s, "#X")) {
    logTerminal("[KET THUC] Ve chu ky thuong");
  }
}

void readUno() {
  while (Serial2.available()) {
    char c = Serial2.read();
    if (c == '\r') continue;
    if (c == '\n') { line[len] = 0; if (len) handleUnoLine(line); len = 0; }
    else if (len < sizeof(line) - 1) line[len++] = c;
  }
}

// ---------- Gui lenh xuong Uno ----------
void sendCmd(char c) {
  if (millis() - lastCmd < 300) return;   // chong bam lien tuc
  lastCmd = millis();
  Serial2.write(c);
  Serial2.write('\n');
}

BLYNK_WRITE(V4) {                          // nut uu tien Bac-Nam
  if (param.asInt() == 1) { sendCmd('N'); logTerminal("[APP] Yeu cau uu tien Bac-Nam"); }
}

BLYNK_WRITE(V5) {                          // nut uu tien Dong-Tay
  if (param.asInt() == 1) { sendCmd('E'); logTerminal("[APP] Yeu cau uu tien Dong-Tay"); }
}

BLYNK_WRITE(V6) {                          // nut huy uu tien
  if (param.asInt() == 1) { sendCmd('X'); logTerminal("[APP] Huy uu tien"); }
}

// ---------- Ket noi Blynk khong chan ----------
BLYNK_CONNECTED() {
  logTerminal("=== HE THONG GIAM SAT NGA TU DA KET NOI ===");
  pushTraffic();
}

void keepConnected() {
  if (Blynk.connected()) { Blynk.run(); return; }
  if (millis() - lastTry < 5000) return;
  lastTry = millis();
  if (WiFi.status() != WL_CONNECTED) { Serial.println(F("Cho Wi-Fi...")); return; }
  Blynk.connect(3000);
}

void setup() {
  Serial.begin(115200);
  Serial2.setRxBufferSize(1024);
  Serial2.begin(9600, SERIAL_8N1, UNO_RX, UNO_TX);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, pass);
  configTime(7 * 3600, 0, "pool.ntp.org", "time.google.com");
  Blynk.config(BLYNK_AUTH_TOKEN);

  timer.setInterval(1000L, pushTraffic);
  Serial.println(F("ESP32 giam sat nga tu khoi dong"));
}

void loop() {
  readUno();
  keepConnected();
  timer.run();
}