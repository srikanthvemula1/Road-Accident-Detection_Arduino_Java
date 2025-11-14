/***************************************************
   Project: Road Accident Detection with Notification Alert
   Components:
   - ESP32
   - Alcohol sensor (digital)
   - Vibration sensor (digital)
   - IR sensor (digital)
   - Buzzer
   - Neo-6M GPS
   - Blynk IoT Cloud (new platform)
***************************************************/

#define BLYNK_TEMPLATE_ID "TMPL3N2KSsg9_"
#define BLYNK_TEMPLATE_NAME "Accident Detection"
#define BLYNK_AUTH_TOKEN "JhdaPpPfAnfSbZeHHVkSsLSRaz_OL9bn"

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <TinyGPSPlus.h>

// --------- Pin definitions ----------
#define ALCOHOL_PIN 32        // Digital input for alcohol sensor (D0 pin)
#define BUZZER 26
#define VIBRATION_SENSOR 25
#define IR_SENSOR 33

// GPS pins (Neo-6M)
#define GPS_RX_PIN 3   // GPS TX → ESP32 RX
#define GPS_TX_PIN 1   // GPS RX → ESP32 TX

// ---------- Notification Timers ----------
const unsigned long ACCIDENT_NOTIFICATION_COOLDOWN = 120000UL; // 2 minutes
const unsigned long ALCOHOL_NOTIFICATION_COOLDOWN = 300000UL;  // 5 minutes

// ---------- Blynk Virtual Pins ----------
#define VPIN_ALCOHOL V0
#define VPIN_VIBRATE V1
#define VPIN_IR      V2
#define VPIN_LAT     V3
#define VPIN_LON     V4
#define VPIN_STATUS  V5

// ---------- WiFi & Blynk Credentials ----------
char auth[] = BLYNK_AUTH_TOKEN;
char ssid[] = "srikanth";
char pass[] = "srikanth";

// ---------- Globals ----------
TinyGPSPlus gps;
HardwareSerial GPSSerial(1);
unsigned long lastAccidentNotify = 0;
unsigned long lastAlcoholNotify = 0;
volatile bool vibrationTriggered = false;
String lastKnownLat = "0.000000";
String lastKnownLon = "0.000000";

// ---------- ISR for Vibration ----------
void IRAM_ATTR vibrationISR() {
  vibrationTriggered = true;
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  delay(100);

  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, LOW);
  pinMode(VIBRATION_SENSOR, INPUT);
  pinMode(IR_SENSOR, INPUT);
  pinMode(ALCOHOL_PIN, INPUT); // ✅ Now as digital sensor

  attachInterrupt(digitalPinToInterrupt(VIBRATION_SENSOR), vibrationISR, RISING);

  GPSSerial.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);

  Blynk.begin(auth, ssid, pass);

  Serial.println(F("Road Accident Detection System Started"));
  blynkStatus("System started");
}

// ---------- Main Loop ----------
void loop() {
  Blynk.run();
  readGPS();
  handleSensors();
  delay(150);
}

// ---------- GPS Reading ----------
void readGPS() {
  while (GPSSerial.available()) {
    gps.encode(GPSSerial.read());
  }

  if (gps.location.isUpdated() || gps.location.isValid()) {
    if (gps.location.isValid()) {
      lastKnownLat = String(gps.location.lat(), 6);
      lastKnownLon = String(gps.location.lng(), 6);      
      Blynk.virtualWrite(VPIN_LAT, lastKnownLat);
      Blynk.virtualWrite(VPIN_LON, lastKnownLon);
      Serial.print("GPS: ");
      Serial.print(lastKnownLat);
      Serial.print(", ");
      Serial.println(lastKnownLon);
    }
  }
}

// ---------- Sensor Handling ----------
void handleSensors() {
  // Alcohol (Digital)
  int alcoholState = digitalRead(ALCOHOL_PIN);
  Blynk.virtualWrite(VPIN_ALCOHOL, alcoholState);

  if (alcoholState == LOW) { // HIGH = Alcohol detected (depends on sensor module)
    Serial.println("⚠️ Alcohol Detected!");
    unsigned long now = millis();

    if (now - lastAlcoholNotify > ALCOHOL_NOTIFICATION_COOLDOWN) {
      lastAlcoholNotify = now;
      alertAlcohol();
    }

    beepBuzzer(200);
  }

  // IR Sensor
  int irState = digitalRead(IR_SENSOR);
  Blynk.virtualWrite(VPIN_IR, irState);
  if (irState == HIGH) {
    Serial.println("IR: Obstacle detected");
  }

  // Vibration Detection
  if (vibrationTriggered) {
    vibrationTriggered = false;
    unsigned long now = millis();
    Serial.println("Vibration detected!");
    Blynk.virtualWrite(VPIN_VIBRATE, 1);

    if (now - lastAccidentNotify > ACCIDENT_NOTIFICATION_COOLDOWN) {
      lastAccidentNotify = now;
      alertAccident();
    } else {
      Serial.println("Accident alert suppressed (cooldown)");
    }

    beepBuzzer(500);
    delay(200);
    Blynk.virtualWrite(VPIN_VIBRATE, 0);
  }
}

// ---------- Buzzer Function ----------
void beepBuzzer(unsigned int ms) {
  digitalWrite(BUZZER, HIGH);
  delay(ms);
  digitalWrite(BUZZER, LOW);
}

// ---------- Accident Alert ----------
void alertAccident() {
  String msg = "🚨 Possible Accident Detected!";
  if (lastKnownLat != "0.000000" && lastKnownLon != "0.000000") {
    msg += " Location: " + lastKnownLat + ", " + lastKnownLon;
    msg += " (https://maps.google.com/?q=" + lastKnownLat + "," + lastKnownLon + ")";
  } else {
    msg += " Location unknown.";
  }

  Serial.println("Sending Accident Alert:");
  Serial.println(msg);

  // ✅ Blynk 2.0 version - send event notification
  Blynk.logEvent("accident_alert", msg);

  blynkStatus("Accident alert sent");
}

// ---------- Alcohol Alert ----------
void alertAlcohol() {
  String msg = "⚠️ High Alcohol Level Detected!";
  if (lastKnownLat != "0.000000" && lastKnownLon != "0.000000") {
    msg += " Location: " + lastKnownLat + ", " + lastKnownLon;
  }

  Serial.println("Sending Alcohol Alert:");
  Serial.println(msg);

  // ✅ Blynk 2.0 version - send event notification
  Blynk.logEvent("alcohol_alert", msg);

  blynkStatus("Alcohol alert sent");
}

// ---------- Status Helper ----------
void blynkStatus(const char *s) {
  Blynk.virtualWrite(VPIN_STATUS, String(s));
  Serial.println(s);
}
