/* =====================================================================
 *  De tai 1 - Xe cap cuu (Arduino Nano + FS1000A 433 MHz)
 *
 *  So do chan:
 *    FS1000A : DATA -> D10, VCC -> VIN (9V, phat xa hon 5V), GND -> GND, ANT -> day dong 17,3 cm
 *    Nguon   : pin 9V (+) -> cong tac -> VIN, pin (-) -> GND
 *    Nut uu tien (tuy chon): D2 <-> GND, chi dung khi PHAT_LIEN_TUC = false
 *    LED bao dang phat: D13 (LED "L" co san tren board)
 *
 *  Goi tin 24 bit khop validateCode() ben Uno:
 *    [ID xe][huong 0/1][checksum = ID ^ huong ^ 0xAA]
 *    vi du ID = 0x01, huong 0 (Bac-Nam) -> 0x0100AB
 *
 *  Thu vien: rc-switch (sui77)
 * ===================================================================== */
#include <RCSwitch.h>
RCSwitch tx;

// ---------- Chan ----------
const uint8_t TX_PIN  = 10;    // DATA cua FS1000A
const uint8_t BTN     = 2;     // nut uu tien Bac - Nam
const uint8_t BTN_DT  = 3;     // nut uu tien Dong - Tay
const uint8_t LED_PIN = 13;    // LED bao dang phat

// ---------- Thong tin xe ----------
const uint8_t CAR_ID = 0x01;   // phai nam trong VALID_IDS ben Uno (0x01 hoac 0x02)
uint8_t dir = 0;               // 0: Bac - Nam, 1: Dong - Tay (doi theo nut bam)

unsigned long makeCode(uint8_t d) {          // ghep goi tin [ID][huong][checksum]
  uint8_t chk = CAR_ID ^ d ^ 0xAA;
  return ((unsigned long)CAR_ID << 16) | ((unsigned long)d << 8) | chk;
}

// ---------- Che do phat ----------
// true : gat cong tac nguon la phat lien tuc
// false: chi phat trong SEND_WINDOW sau khi bam nut D2
const bool PHAT_LIEN_TUC = false;

const unsigned long SEND_WINDOW = 8000;   // thoi gian phat khi dung nut (ms)
const unsigned long SEND_EVERY  = 300;    // chu ky phat mot goi (ms)

bool sending = false;
unsigned long tStart = 0, tLast = 0;
unsigned long code;                        // goi tin tinh san trong setup()

void setup() {
  Serial.begin(115200);
  pinMode(BTN, INPUT_PULLUP);
  pinMode(BTN_DT, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);

  tx.enableTransmit(TX_PIN);
  tx.setProtocol(1);           // trung protocol mac dinh ben thu
  tx.setRepeatTransmit(4);     // 4 lan x ~45 ms = ~180 ms < SEND_EVERY, chua khe nghi cho xe thu 2

  code = makeCode(dir);

  Serial.print(F("Xe cap cuu san sang, ma phat: 0x"));
  Serial.println(code, HEX);
  Serial.println(PHAT_LIEN_TUC ? F("Che do phat lien tuc")
                               : F("Bam nut D2 de phat uu tien"));
}

void loop() {
  // ----- Che do nut bam (bo qua khi phat lien tuc) -----
  if (!PHAT_LIEN_TUC) {
    if (!sending) {
      if (digitalRead(BTN) == LOW)         dir = 0;   // nut D2: Bac - Nam
      else if (digitalRead(BTN_DT) == LOW) dir = 1;   // nut D3: Dong - Tay
      else return;                                     // chua bam nut nao
      code = makeCode(dir);
      sending = true; tStart = millis(); tLast = 0;
      Serial.print(F("Bat dau phat "));
      Serial.print(dir == 0 ? F("BAC-NAM") : F("DONG-TAY"));
      Serial.print(F(", ma 0x")); Serial.println(code, HEX);
    }
    if (!sending) return;

    if (millis() - tStart >= SEND_WINDOW) {
      sending = false;
      digitalWrite(LED_PIN, LOW);
      Serial.println(F("Dung phat"));
      return;
    }
  }

  // ----- Phat goi tin -----
  if (millis() - tLast >= SEND_EVERY) {
    tLast = millis();
    digitalWrite(LED_PIN, HIGH);
    tx.send(code, 24);
    digitalWrite(LED_PIN, LOW);
  }
}
