// =====================================================================
//  MOUSE DROID — DROID sketch  (Waveshare ESP32-S3-Zero)  *** droid board ***
//  Libraries needed: DFRobotDFPlayerMini   (servo runs on native LEDC)
//  Arduino-ESP32 core 3.x.  Board: "ESP32S3 Dev Module"
//  Tools -> USB CDC On Boot: ENABLED (needed to see the MAC print)
//  TB6612: STBY -> 3V3, VCC -> 3V3 (both hardwired).
// =====================================================================
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <DFRobotDFPlayerMini.h>

// --- S3-Zero pins (avoids GPIO0 boot btn, GPIO3 strapping, 43/44 UART0) ---
#define PWMA 1
#define AIN1 2
#define AIN2 4
#define PWMB 5
#define BIN1 6
#define BIN2 7
#define SERVO_PIN 8
#define DF_TX 11          // S3 TX -> DFPlayer RX (1k resistor in this line)
#define DF_RX 12          // S3 RX <- DFPlayer TX
#define LED_PIN 21        // S3-Zero onboard WS2812 (NOT GPIO10 like the C3)

#define PWM_FREQ 20000
#define PWM_RES  8
#define STEER_CENTER 90   // trim to your linkage
#define STEER_RANGE  60
#define DRIVE_DEADBAND 15
#define FAILSAFE_MS  300

// Motor trim: scale each side 0.00-1.00 to match speeds (tune later)
#define TRIM_L 1.00f
#define TRIM_R 1.00f

typedef struct {          // MUST match the remote exactly
  int16_t throttle;
  int16_t steering;
  uint8_t mode;
  uint8_t sound;
  uint8_t aux;
} ControlPacket;

ControlPacket rx;
volatile uint32_t lastRxMs = 0;
uint8_t lastSound = 0;

HardwareSerial dfSerial(1);
DFRobotDFPlayerMini df;

// ---------- Native LEDC servo ----------
void steerWrite(int deg) {
  deg = constrain(deg, 0, 180);
  int us = map(deg, 0, 180, 1000, 2000);
  ledcWrite(SERVO_PIN, (us * 16383L) / 20000);   // us -> 14-bit duty @ 50 Hz
}

void onRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (len == sizeof(ControlPacket)) {
    memcpy((void*)&rx, data, sizeof(rx));
    lastRxMs = millis();
  }
}

void setMotor(int pwmPin, int in1, int in2, int speed) {
  int duty = constrain(abs(speed), 0, 255);
  if (duty == 0) {                 // idle -> coast (both IN low)
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
  } else {
    bool fwd = speed >= 0;
    digitalWrite(in1, fwd ? HIGH : LOW);
    digitalWrite(in2, fwd ? LOW  : HIGH);
  }
  ledcWrite(pwmPin, duty);
}

void stopAll() {
  setMotor(PWMA, AIN1, AIN2, 0);
  setMotor(PWMB, BIN1, BIN2, 0);
  steerWrite(STEER_CENTER);
}

void setup() {
  Serial.begin(115200);
  rgbLedWrite(LED_PIN, 32, 0, 32);   // PURPLE = booting

  pinMode(AIN1, OUTPUT); pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT); pinMode(BIN2, OUTPUT);

  ledcAttach(PWMA, PWM_FREQ, PWM_RES);      // motor A @ 20 kHz
  ledcAttach(PWMB, PWM_FREQ, PWM_RES);      // motor B @ 20 kHz
  ledcAttach(SERVO_PIN, 50, 14);            // servo   @ 50 Hz, 14-bit
  steerWrite(STEER_CENTER);

  rgbLedWrite(LED_PIN, 0, 0, 32);      // BLUE = peripherals OK, starting DFPlayer
  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);
  if (df.begin(dfSerial, /*isACK=*/false, /*doReset=*/true)) df.volume(15);  // easier on the amp w/ 4-ohm speaker

  rgbLedWrite(LED_PIN, 0, 32, 32);     // CYAN = DFPlayer done, starting WiFi
  WiFi.mode(WIFI_STA);
  Serial.print("Droid MAC: ");
  Serial.println(WiFi.macAddress());       // <- copy this into the remote sketch (it WILL differ from the old C3!)

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    rgbLedWrite(LED_PIN, 32, 16, 0);   // ORANGE = radio init failed
    return;
  }
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_now_register_recv_cb(onRecv);

  stopAll();
  rgbLedWrite(LED_PIN, 32, 0, 0);      // RED = booted, waiting for remote
}

void loop() {
  if (millis() - lastRxMs >= FAILSAFE_MS) {   // link lost -> stop
    stopAll();
    rgbLedWrite(LED_PIN, 32, 0, 0);           // RED = no remote
  } else {
    rgbLedWrite(LED_PIN, 0, 32, 0);           // GREEN = link alive

    int drive = map(rx.throttle, -512, 511, -255, 255);
    if (abs(drive) < DRIVE_DEADBAND) drive = 0;
    setMotor(PWMA, AIN1, AIN2, (int)(drive * TRIM_L));
    setMotor(PWMB, BIN1, BIN2, (int)(drive * TRIM_R));

    // range ends swapped to un-mirror the steering (left = left)
    int angle = STEER_CENTER + map(rx.steering, -512, 511, STEER_RANGE, -STEER_RANGE);
    steerWrite(constrain(angle, STEER_CENTER - STEER_RANGE, STEER_CENTER + STEER_RANGE));

    if (rx.sound != 0 && rx.sound != lastSound) df.play(rx.sound);
    lastSound = rx.sound;
  }
  delay(10);
}
