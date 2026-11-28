/*
  Mini Pipe Inspector — scanning obstacle & leak detector
  Author: Ivanna Khotynska
  Platform: Arduino Uno (simulated in Wokwi)

  What it does
  - A servo sweeps an ultrasonic sensor (HC-SR04) from 0° to 180°,
    like the scanning head of a pipe-inspection robot.
  - At each angle it takes 5 distance readings and uses the MEDIAN,
    so single noisy readings don't cause false alarms.
  - A DHT22 measures humidity; high humidity = possible leak.
  - Status is shown with LEDs (green / yellow / red) and a buzzer.
  - Every measurement is logged to Serial as CSV, so the data
    can be plotted or analysed later.

  Wiring
  - HC-SR04: TRIG -> D9, ECHO -> D10
  - Servo:   PWM  -> D6
  - DHT22:   DATA -> D2
  - LEDs:    green -> D4, yellow -> D5, red -> D7 (each via 220 Ω)
  - Buzzer:  D8
*/

#include <Servo.h>
#include <DHT.h>

// ---------- Pins ----------
const uint8_t PIN_TRIG   = 9;
const uint8_t PIN_ECHO   = 10;
const uint8_t PIN_SERVO  = 6;
const uint8_t PIN_DHT    = 2;
const uint8_t PIN_GREEN  = 4;
const uint8_t PIN_YELLOW = 5;
const uint8_t PIN_RED    = 7;
const uint8_t PIN_BUZZER = 8;

// ---------- Settings ----------
const float ALERT_CM      = 20.0;   // obstacle closer than this -> ALERT
const float WARN_CM       = 50.0;   // closer than this -> WARNING
const float LEAK_HUMIDITY = 70.0;   // % relative humidity -> possible leak
const int   ANGLE_STEP    = 15;     // degrees per scan step
const unsigned long STEP_INTERVAL_MS = 300;   // time between scan steps
const unsigned long DHT_INTERVAL_MS  = 2000;  // DHT22 needs >= 2 s between reads
const int   SAMPLES       = 5;      // readings per angle for the median filter

enum Status { STATUS_OK, STATUS_WARNING, STATUS_ALERT };

Servo scanner;
DHT dht(PIN_DHT, DHT22);

int angle = 0;
int direction = 1;                  // +1 sweeping right, -1 sweeping left
float humidity = NAN;
float temperature = NAN;
float closestCm = 999.0;            // closest obstacle in the current sweep
int closestAngle = -1;
unsigned long lastStep = 0;
unsigned long lastDht = 0;

// ---------- Sensors ----------

// One raw distance reading in cm. Returns -1 if nothing was detected.
float readDistanceOnce() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 30000UL);  // ~5 m max
  if (duration == 0) return -1.0;
  return duration * 0.0343 / 2.0;   // speed of sound: 343 m/s, there and back
}

// Median of several readings: robust against single noisy spikes.
float readDistanceFiltered() {
  float values[SAMPLES];
  int count = 0;
  for (int i = 0; i < SAMPLES; i++) {
    float d = readDistanceOnce();
    if (d > 0) values[count++] = d;
    delay(5);
  }
  if (count == 0) return -1.0;

  // simple insertion sort (tiny array)
  for (int i = 1; i < count; i++) {
    float key = values[i];
    int j = i - 1;
    while (j >= 0 && values[j] > key) {
      values[j + 1] = values[j];
      j--;
    }
    values[j + 1] = key;
  }
  return values[count / 2];
}

void updateHumidity() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h)) humidity = h;
  if (!isnan(t)) temperature = t;
}

// ---------- Decision logic ----------

Status classify(float distanceCm, float hum) {
  bool leak = !isnan(hum) && hum >= LEAK_HUMIDITY;
  bool hasReading = distanceCm > 0;

  if (leak || (hasReading && distanceCm < ALERT_CM)) return STATUS_ALERT;
  if (hasReading && distanceCm < WARN_CM)            return STATUS_WARNING;
  return STATUS_OK;
}

const char* statusName(Status s) {
  switch (s) {
    case STATUS_ALERT:   return "ALERT";
    case STATUS_WARNING: return "WARNING";
    default:             return "OK";
  }
}

void showStatus(Status s) {
  digitalWrite(PIN_GREEN,  s == STATUS_OK);
  digitalWrite(PIN_YELLOW, s == STATUS_WARNING);
  digitalWrite(PIN_RED,    s == STATUS_ALERT);

  if (s == STATUS_ALERT) tone(PIN_BUZZER, 1000, 150);  // short beep
  else noTone(PIN_BUZZER);
}

// ---------- Main ----------

void setup() {
  Serial.begin(115200);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_GREEN, OUTPUT);
  pinMode(PIN_YELLOW, OUTPUT);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  scanner.attach(PIN_SERVO);
  scanner.write(angle);
  dht.begin();

  Serial.println(F("# Mini Pipe Inspector started"));
  Serial.println(F("time_ms,angle_deg,distance_cm,humidity_pct,temp_c,status"));
}

void loop() {
  unsigned long now = millis();

  if (now - lastDht >= DHT_INTERVAL_MS) {
    lastDht = now;
    updateHumidity();
  }

  if (now - lastStep >= STEP_INTERVAL_MS) {
    lastStep = now;

    float distance = readDistanceFiltered();
    Status status = classify(distance, humidity);
    showStatus(status);

    if (distance > 0 && distance < closestCm) {
      closestCm = distance;
      closestAngle = angle;
    }

    // CSV log line
    Serial.print(now);            Serial.print(',');
    Serial.print(angle);          Serial.print(',');
    Serial.print(distance, 1);    Serial.print(',');
    Serial.print(humidity, 1);    Serial.print(',');
    Serial.print(temperature, 1); Serial.print(',');
    Serial.println(statusName(status));

    // Move the scanning head; report a summary at each end of the sweep
    angle += direction * ANGLE_STEP;
    if (angle >= 180 || angle <= 0) {
      angle = constrain(angle, 0, 180);
      direction = -direction;

      Serial.print(F("# Sweep done. Closest obstacle: "));
      if (closestAngle >= 0) {
        Serial.print(closestCm, 1);
        Serial.print(F(" cm at "));
        Serial.print(closestAngle);
        Serial.println(F(" deg"));
      } else {
        Serial.println(F("none detected"));
      }
      closestCm = 999.0;
      closestAngle = -1;
    }
    scanner.write(angle);
  }
}
