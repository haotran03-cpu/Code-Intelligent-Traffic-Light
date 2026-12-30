/* =====================================================================
 *  De tai 1 - He thong den giao thong thong minh uu tien xe cap cuu
 *  Bo dieu khien trung tam: Arduino Uno (nga tu)
 *
 *  Chuc nang:
 *    - Chu trinh den 2 pha: Xanh 10 s, Vang 3 s, Do toan phan 2 s
 *    - Nhan tin hieu uu tien RF 433 MHz tu xe cap cuu (RCSwitch, INT0 = D2)
 *    - Nhan lenh tu app Blynk qua ESP32 (SoftwareSerial, RX = A2)
 *    - Cat pha xung dot an toan (giu Xanh toi thieu, qua Vang + Do toan phan)
 *    - Ket thuc uu tien: mat tin hieu RF 5 s, lenh huy tu app, hoac tran 20 s
 *    - LCD 16x2 I2C hien trang thai va thoi gian con lai
 *    - Gui ban tin trang thai qua Serial cho ESP32 (dong bat dau bang '#')
 *
 *  Goi tin RF 24 bit tu Nano: [ID xe][huong 0/1][checksum = ID ^ huong ^ 0xAA]
 *  Lenh tu ESP32: N (uu tien Bac-Nam), E (uu tien Dong-Tay), X (huy)
 *
 *  Thu vien: rc-switch, LiquidCrystal_I2C
 * ===================================================================== */
#include <RCSwitch.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SoftwareSerial.h>

#define SIMULATION 0

// ===================== PHAN BO CHAN =====================
const uint8_t NS_R = 4, NS_Y = 5, NS_G = 6;      // den huong Bac - Nam
const uint8_t EW_R = 7, EW_Y = 8, EW_G = A0;     // den huong Dong - Tay
const uint8_t BTN_NS = 3;                        // nut gia lap Bac - Nam (INT1)
const uint8_t BTN_EW = A3;                       // nut gia lap Dong - Tay
const uint8_t ESP_RX = A2, ESP_TX = A1;          // A2 nhan lenh tu ESP32 GPIO17; A1 khong noi
// Module thu RF: DATA -> D2 (INT0)
// LCD I2C: SDA -> A4, SCL -> A5
// TX (D1) -> RX ESP32 qua cau phan ap 5V -> 3.3V (1k + 2k)

// ===================== THONG SO HE THONG =====================
const uint32_t EMG_TIMEOUT  = 5000;      // mat tin hieu 5 s -> ket thuc uu tien
const uint32_t EMG_MAX      = 20000;     // tran tuyet doi cua Xanh uu tien
const uint32_t COOLDOWN     = 15000;     // bo qua xe vua duoc phuc vu trong 15 s
const uint32_t MIN_GREEN    = 4000;      // Xanh xung dot duoc giu it nhat 4 s truoc khi bi cat
const uint32_t BTN_DEBOUNCE = 300;       // chong rung nut nhan
const uint8_t  VALID_IDS[]  = {0x01, 0x02};   // danh sach xe hop le

// ===================== BANG TRANG THAI =====================
enum State : uint8_t { NS_GREEN, NS_YELLOW, ALL_RED_1, EW_GREEN, EW_YELLOW, ALL_RED_2, EMG_GREEN };
enum Color : uint8_t { RED, YELLOW, GREEN };

struct StateInfo { Color ns; Color ew; uint32_t duration; };

const StateInfo TABLE[6] = {
  {GREEN,  RED,    10000},   // NS_GREEN
  {YELLOW, RED,     3000},   // NS_YELLOW
  {RED,    RED,     2000},   // ALL_RED_1
  {RED,    GREEN,  10000},   // EW_GREEN
  {RED,    YELLOW,  3000},   // EW_YELLOW
  {RED,    RED,     2000},   // ALL_RED_2
};

const char* const STATE_NAME[7] = {
  "NS_GREEN", "NS_YELLOW", "ALL_RED_1", "EW_GREEN", "EW_YELLOW", "ALL_RED_2", "EMG_GREEN"
};
const char* const COLOR_NAME[3] = {"DO  ", "VANG", "XANH"};

// ===================== DOI TUONG THU VIEN =====================
RCSwitch rf;
LiquidCrystal_I2C lcd(0x27, 16, 2);      // doi 0x3F neu I2C scanner bao dia chi khac
SoftwareSerial esp(ESP_RX, ESP_TX);

// ===================== BIEN TRANG THAI =====================
uint8_t  state;
uint32_t stateStart;
Color    curNs, curEw;
bool     emgActive  = false;
bool     manualHold = false;   // uu tien tu app: giu den khi huy hoac cham tran
uint8_t  emgDir;               // 0: Bac - Nam, 1: Dong - Tay
uint8_t  emgId;                // ID xe dang duoc uu tien
uint32_t lastSeen;             // lan cuoi nhan tin hieu uu tien
uint8_t  lastServedId  = 0xFF; // ID xe vua duoc phuc vu xong
uint32_t lastServedEnd = 0;    // thoi diem ket thuc uu tien gan nhat
uint8_t  lastServedDir = 0xFF; // huong vua duoc phuc vu xong
uint32_t lastBtn = 0;
uint32_t lastLcd = 0;
volatile bool btnFlag = false;

#if SIMULATION
bool     simAvail = false;
uint32_t simCode;
#endif

// ===================== NGAT =====================
void isrNS() { btnFlag = true; }

// ===================== DIEU KHIEN DEN =====================
void writeColor(uint8_t r, uint8_t y, uint8_t g, Color c) {
  digitalWrite(r, c == RED);
  digitalWrite(y, c == YELLOW);
  digitalWrite(g, c == GREEN);
}

void setLights(Color ns, Color ew) {
  curNs = ns; curEw = ew;
  writeColor(NS_R, NS_Y, NS_G, ns);
  writeColor(EW_R, EW_Y, EW_G, ew);
}

void enterState(uint8_t s) {
  state = s;
  stateStart = millis();
  if (s == EMG_GREEN)
    setLights(emgDir == 0 ? GREEN : RED, emgDir == 1 ? GREEN : RED);
  else
    setLights(TABLE[s].ns, TABLE[s].ew);
  Serial.print(millis()); Serial.print(F(" ms -> ")); Serial.println(STATE_NAME[s]);  // nhat ky
  Serial.print(F("#S,")); Serial.println(STATE_NAME[s]);                              // ban tin cho ESP32
}

// ===================== GIAI MA RF =====================
bool isValidId(uint8_t id) {
  for (uint8_t i = 0; i < sizeof(VALID_IDS); i++)
    if (VALID_IDS[i] == id) return true;
  return false;
}

bool validateCode(uint32_t code, uint8_t bits, uint8_t *dir, uint8_t *id) {
  if (bits != 24) return false;
  uint8_t i   = (code >> 16) & 0xFF;
  uint8_t d   = (code >> 8)  & 0xFF;
  uint8_t chk =  code        & 0xFF;
  if ((uint8_t)(i ^ d ^ 0xAA) != chk) return false;
  if (!isValidId(i)) return false;
  if (d > 1) return false;
  *dir = d;
  *id  = i;
  return true;
}

bool checkEmergencyRequest(uint8_t *dir, uint8_t *id) {
  uint32_t code;
  uint8_t  bits;
  if (rf.available()) {
    code = rf.getReceivedValue();
    bits = rf.getReceivedBitlength();
    rf.resetAvailable();
  }
#if SIMULATION
  else if (simAvail) {
    code = simCode;
    bits = 24;
    simAvail = false;
  }
#endif
  else return false;

  if (bits != 24) return false;                    // nhieu RF: bo qua im lang
  if (validateCode(code, bits, dir, id)) return true;
  Serial.print(F("Loai ma khong hop le: 0x")); Serial.println(code, HEX);
  return false;
}

// ===================== XU LY UU TIEN =====================
void handleRequest(uint8_t dir, uint8_t id) {
  if (emgActive) {                         // dang uu tien: chi gia han cho dung huong
    if (dir == emgDir) lastSeen = millis();
    return;
  }
  // Xe vua duoc phuc vu xong: bo qua trong COOLDOWN (lenh thu cong ID 0x00 khong bi chan)
  if (id != 0x00 && id == lastServedId && dir == lastServedDir && millis() - lastServedEnd < COOLDOWN) return;

  emgActive = true;
  emgDir = dir;
  emgId  = id;
  lastSeen = millis();
  Serial.print(F("Yeu cau uu tien: huong ")); Serial.print(dir == 0 ? F("BAC-NAM") : F("DONG-TAY"));
  Serial.print(F(", ID 0x")); Serial.println(id, HEX);
  Serial.print(F("#E,")); Serial.print(dir); Serial.print(','); Serial.println(id);

  if ((dir == 0 && state == NS_GREEN) || (dir == 1 && state == EW_GREEN))
    enterState(EMG_GREEN);                 // dang Xanh dung huong: giu Xanh
  // Xanh huong xung dot: updateLights() cat khi du MIN_GREEN
  // dang Vang / Do toan phan: de het thoi gian, updateLights() re nhanh
}

void finishEmergency() {                   // ket thuc khi dang Xanh uu tien
  emgActive     = false;
  manualHold    = false;
  lastServedId  = emgId;
  lastServedDir = emgDir;
  lastServedEnd = millis();
  Serial.println(F("Ket thuc uu tien"));
  Serial.println(F("#X"));
  enterState(emgDir == 0 ? NS_YELLOW : EW_YELLOW);   // tra Xanh cho huong da cho
}

void cancelEmergency() {                   // lenh huy tu app
  if (!emgActive) return;
  if (state == EMG_GREEN) { finishEmergency(); return; }
  emgActive  = false;                      // chua vao Xanh uu tien: bo yeu cau, chay tiep chu trinh
  manualHold = false;
  Serial.println(F("Huy uu tien"));
  Serial.println(F("#X"));
}

void updateLights() {
  uint32_t now = millis();

  if (state == EMG_GREEN) {
    uint32_t ref = ((int32_t)(lastSeen - stateStart) > 0) ? lastSeen : stateStart;
    bool lost = !manualHold && (now - ref > EMG_TIMEOUT);    // lenh app khong het theo timeout
    if (lost || now - stateStart > EMG_MAX) finishEmergency();
    return;
  }

  // Dang uu tien ma con o NS_GREEN / EW_GREEN thi chac chan la huong xung dot: cat sau MIN_GREEN
  if (emgActive && (state == NS_GREEN || state == EW_GREEN) && now - stateStart >= MIN_GREEN) {
    enterState(state + 1);                 // NS_GREEN -> NS_YELLOW, EW_GREEN -> EW_YELLOW
    return;
  }

  if (now - stateStart < TABLE[state].duration) return;

  if (emgActive && (state == ALL_RED_1 || state == ALL_RED_2))
    enterState(EMG_GREEN);
  else
    enterState((state + 1) % 6);
}

// ===================== LENH TU APP (qua ESP32) =====================
void pollEsp() {
  while (esp.available()) {
    char c = esp.read();
    if (c == 'N' || c == 'E') {
      uint8_t d = (c == 'E') ? 1 : 0;
      Serial.print(F("Lenh tu app: ")); Serial.println(c);
      handleRequest(d, 0x00);
      if (emgActive && emgDir == d) manualHold = true;
    } else if (c == 'X') {
      Serial.println(F("Lenh tu app: X"));
      cancelEmergency();
    }
  }
}

// ===================== MAN HINH LCD =====================
void updateLCD() {
  if (millis() - lastLcd < 200) return;
  lastLcd = millis();

  char line[17];
  snprintf(line, sizeof(line), "BN:%s DT:%s", COLOR_NAME[curNs], COLOR_NAME[curEw]);
  lcd.setCursor(0, 0); lcd.print(line);

  if (state == EMG_GREEN) {
    snprintf(line, sizeof(line), "UU TIEN:%-8s", emgDir == 0 ? "BAC-NAM" : "DONG-TAY");
  } else {
    uint32_t elapsed = millis() - stateStart;
    uint32_t remain  = (TABLE[state].duration > elapsed)
                       ? (TABLE[state].duration - elapsed + 999) / 1000 : 0;
    if (remain > 99) remain = 99;
    snprintf(line, sizeof(line), "Con lai: %2u s   ", (unsigned)remain);
  }
  lcd.setCursor(0, 1); lcd.print(line);
}

// ===================== GIA LAP QUA SERIAL (Wokwi) =====================
#if SIMULATION
void pollSerial() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  s.toUpperCase();
  if (s.length() == 0) return;
  if (s.startsWith("0X")) s = s.substring(2);
  simCode  = strtoul(s.c_str(), NULL, 16);
  simAvail = true;
  Serial.print(F("[SIM] Nhan ma RF: 0x")); Serial.println(simCode, HEX);
}
#endif

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(9600);
  Serial.setTimeout(50);
  esp.begin(9600);

  uint8_t outs[] = {NS_R, NS_Y, NS_G, EW_R, EW_Y, EW_G};
  for (uint8_t i = 0; i < 6; i++) pinMode(outs[i], OUTPUT);
  pinMode(BTN_NS, INPUT_PULLUP);
  pinMode(BTN_EW, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BTN_NS), isrNS, FALLING);

  rf.enableReceive(0);          // INT0 = chan D2

  lcd.init();
  lcd.backlight();
  lcd.clear();

  Serial.println(F("He thong den giao thong uu tien xe cap cuu - khoi dong"));
  enterState(NS_GREEN);
}

void loop() {
  uint8_t dir, id;

  if (btnFlag) {                                          // nut Bac - Nam (ngat INT1)
    btnFlag = false;
    if (millis() - lastBtn > BTN_DEBOUNCE) { lastBtn = millis(); handleRequest(0, 0x00); }
  }
  if (digitalRead(BTN_EW) == LOW && millis() - lastBtn > BTN_DEBOUNCE) {   // nut Dong - Tay
    lastBtn = millis();
    handleRequest(1, 0x00);
  }

#if SIMULATION
  pollSerial();
#endif

  pollEsp();                                                       // lenh tu app
  if (checkEmergencyRequest(&dir, &id)) handleRequest(dir, id);   // tin hieu RF

  updateLights();
  updateLCD();
}