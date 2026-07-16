// =====================================================================
//  MOUSE DROID — REMOTE sketch  (ESP32-S3)   *** flash to the S3 remote ***
//  Libraries: NONE beyond the core.  Arduino-ESP32 core 3.x.
//  Tools -> USB CDC On Boot: ENABLED (for serial debug)
//
//  CALIBRATION: hold the AUX switch while powering on / resetting.
//  The LCD walks you through it and saves values to flash (survives reflash).
// =====================================================================
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <Preferences.h>

// --- S3 remote pins ---
#define THROTTLE_PIN 1     // LEFT stick VRy   (ADC1)
#define STEER_PIN    2     // RIGHT stick VRx  (ADC1)
#define SOUND_SW     4     // momentary -> GND
#define MODE_SW      5     // toggle    -> GND
#define AUX_SW       6     // spare     -> GND  (also: hold at boot = calibrate)
#define LCD_TX       17    // S3 TX -> LCD RX/SI pin

HardwareSerial lcd(1);
#define LCD_BAUD 9600      // match the LCD's baud switches

// !!! Replace with YOUR droid's MAC (printed by the droid at boot)
uint8_t droidMac[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};

typedef struct {           // MUST match the droid exactly
  int16_t throttle;
  int16_t steering;
  uint8_t mode;
  uint8_t sound;
  uint8_t aux;
} ControlPacket;

ControlPacket tx;

// --- Calibration values (loaded from flash; defaults if never calibrated) ---
int thrMin = 10, thrMid = 2048, thrMax = 4085;
int strMin = 10, strMid = 2048, strMax = 4085;
#define DEADBAND 35

Preferences prefs;
volatile uint32_t lastAckMs = 0;
#define LINK_TIMEOUT_MS 500
uint32_t lastLcdMs = 0;

// ---------------- LCD helpers ----------------
void lcdLine(uint8_t row, String s) {
  lcd.write(row == 0 ? 128 : 148);
  while (s.length() < 16) s += ' ';
  lcd.print(s.substring(0, 16));
}

// ---------------- Stick math ----------------
int16_t axisToCmd(int raw, int lo, int mid, int hi) {
  if (raw > mid + DEADBAND) return constrain(map(raw, mid, hi,  0,  511), 0,  511);
  if (raw < mid - DEADBAND) return constrain(map(raw, lo, mid, -512, 0), -512, 0);
  return 0;
}

void onSent(const wifi_tx_info_t* info, esp_now_send_status_t status) {
  if (status == ESP_NOW_SEND_SUCCESS) lastAckMs = millis();
}

// ---------------- Calibration routine ----------------
// Averages 32 reads to kill noise.
int readAvg(int pin) {
  long sum = 0;
  for (int i = 0; i < 32; i++) { sum += analogRead(pin); delay(2); }
  return sum / 32;
}

// Waits for SOUND switch press+release, so each step is user-paced.
void waitForPress() {
  while (digitalRead(SOUND_SW) == HIGH) delay(10);   // wait for press
  delay(50);
  while (digitalRead(SOUND_SW) == LOW)  delay(10);   // wait for release
  delay(50);
}

void calibrate() {
  lcdLine(0, "CALIBRATION");
  lcdLine(1, "SOUND btn = next");
  delay(1500);

  // 1. Centers
  lcdLine(0, "Center sticks");
  lcdLine(1, "then press SOUND");
  waitForPress();
  thrMid = readAvg(THROTTLE_PIN);
  strMid = readAvg(STEER_PIN);

  // 2. Throttle max (full forward)
  lcdLine(0, "THROTTLE fwd");
  lcdLine(1, "hold + press");
  waitForPress();
  thrMax = readAvg(THROTTLE_PIN);

  // 3. Throttle min (full back)
  lcdLine(0, "THROTTLE back");
  lcdLine(1, "hold + press");
  waitForPress();
  thrMin = readAvg(THROTTLE_PIN);

  // 4. Steering max (full right)
  lcdLine(0, "STEER right");
  lcdLine(1, "hold + press");
  waitForPress();
  strMax = readAvg(STEER_PIN);

  // 5. Steering min (full left)
  lcdLine(0, "STEER left");
  lcdLine(1, "hold + press");
  waitForPress();
  strMin = readAvg(STEER_PIN);

  // Save to flash
  prefs.begin("droidcal", false);
  prefs.putInt("thrMin", thrMin); prefs.putInt("thrMid", thrMid); prefs.putInt("thrMax", thrMax);
  prefs.putInt("strMin", strMin); prefs.putInt("strMid", strMid); prefs.putInt("strMax", strMax);
  prefs.end();

  Serial.printf("CAL thr: %d/%d/%d  str: %d/%d/%d\n",
                thrMin, thrMid, thrMax, strMin, strMid, strMax);

  lcdLine(0, "SAVED");
  lcdLine(1, String("C") + thrMid + " " + strMid);
  delay(2000);
}

void loadCal() {
  prefs.begin("droidcal", true);          // read-only
  thrMin = prefs.getInt("thrMin", thrMin);
  thrMid = prefs.getInt("thrMid", thrMid);
  thrMax = prefs.getInt("thrMax", thrMax);
  strMin = prefs.getInt("strMin", strMin);
  strMid = prefs.getInt("strMid", strMid);
  strMax = prefs.getInt("strMax", strMax);
  prefs.end();

  Serial.printf("Loaded cal thr: %d/%d/%d  str: %d/%d/%d\n",
                thrMin, thrMid, thrMax, strMin, strMid, strMax);
}

void drawStatus() {
  bool connected = (millis() - lastAckMs) < LINK_TIMEOUT_MS;
  if (connected) {
    lcdLine(0, String("DROID OK T") + tx.throttle);
    lcdLine(1, String("S") + tx.steering +
               " M" + tx.mode + " S" + tx.sound + " A" + tx.aux);
  } else {
    lcdLine(0, "** NO DROID **");
    lcdLine(1, "check pwr/range");
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  pinMode(SOUND_SW, INPUT_PULLUP);
  pinMode(MODE_SW,  INPUT_PULLUP);
  pinMode(AUX_SW,   INPUT_PULLUP);

  lcd.begin(LCD_BAUD, SERIAL_8N1, -1, LCD_TX);
  delay(100);
  lcd.write(12); delay(5);              // clear

  loadCal();

  // Hold AUX at boot -> enter calibration
  if (digitalRead(AUX_SW) == LOW) calibrate();

  lcdLine(0, "MOUSE DROID RC");
  lcdLine(1, "linking...");

  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) { lcdLine(1, "ESPNOW FAIL"); return; }
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_now_register_send_cb(onSent);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, droidMac, 6);
  peer.channel = 1;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
}

void loop() {
  tx.throttle = axisToCmd(analogRead(THROTTLE_PIN), thrMin, thrMid, thrMax);
  tx.steering = axisToCmd(analogRead(STEER_PIN),    strMin, strMid, strMax);
  tx.sound = (digitalRead(SOUND_SW) == LOW) ? 1 : 0;
  tx.mode  = (digitalRead(MODE_SW)  == LOW) ? 1 : 0;
  tx.aux   = (digitalRead(AUX_SW)   == LOW) ? 1 : 0;

  esp_now_send(droidMac, (uint8_t*)&tx, sizeof(tx));

  if (millis() - lastLcdMs > 200) {
    drawStatus();
    lastLcdMs = millis();
  }
  delay(20);   // 50 Hz
}
