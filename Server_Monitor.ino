#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <DHT.h>
#include <LiquidCrystal_I2C.h>
#include <BMA222.h>
#include "secrets.h"

// ---------- Pin assumptions: verify against your actual wiring ----------
#define DHT_PIN 4
#define DHT_TYPE DHT11
#define GAS_PIN 34       // ADC1 input-only pin
#define VOLTAGE_PIN 35   // ADC1 input-only pin
#define CURRENT_PIN 32   // ADC1 input pin
#define BUZZER_PIN 25

// ---------- Example calibration values: MUST be calibrated ----------
const int GAS_THRESHOLD = 500;                 // Example only
const float TEMP_THRESHOLD_C = 32.0;           // Example only
const float VOLTAGE_DIVIDER_RATIO = 5.0;       // Replace with your divider ratio
const float CURRENT_SENSOR_ZERO_V = 1.65;      // Example for some sensors; calibrate
const float CURRENT_SENSOR_SENSITIVITY_V_PER_A = 0.100; // Example only

const unsigned long SEND_INTERVAL_MS = 5000;

DHT dht(DHT_PIN, DHT_TYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2); // Change address if your LCD uses another one
BMA222 vibrationSensor;

unsigned long lastSend = 0;

float readAverageVoltage(int pin, int samples = 20) {
  uint32_t total = 0;
  for (int i = 0; i < samples; i++) {
    total += analogRead(pin);
    delay(3);
  }
  float raw = (float)total / samples;
  return raw * (3.3f / 4095.0f);
}

float readVoltage() {
  float adcVolts = readAverageVoltage(VOLTAGE_PIN);
  return adcVolts * VOLTAGE_DIVIDER_RATIO;
}

float readCurrent() {
  float sensorVolts = readAverageVoltage(CURRENT_PIN);
  return (sensorVolts - CURRENT_SENSOR_ZERO_V) /
         CURRENT_SENSOR_SENSITIVITY_V_PER_A;
}

void showStatus(float temp, float humidity, int gas, bool alert) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(temp, 1);
  lcd.print("C H:");
  lcd.print(humidity, 0);
  lcd.print("%");

  lcd.setCursor(0, 1);
  lcd.print(alert ? "ALERT " : "NORMAL ");
  lcd.print("Gas:");
  lcd.print(gas);
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(GAS_PIN, INPUT);
  pinMode(VOLTAGE_PIN, INPUT);
  pinMode(CURRENT_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Wire.begin(21, 22); // Default ESP32 I2C pins; change if wired differently
  dht.begin();
  lcd.init();
  lcd.backlight();

  vibrationSensor.begin();
  Serial.print("BMA222 chip ID: ");
  Serial.println(vibrationSensor.chipID());

  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("WiFi connected. IP: ");
  Serial.println(WiFi.localIP());

  lcd.clear();
  lcd.print("WiFi connected");
}

void loop() {
  if (millis() - lastSend < SEND_INTERVAL_MS) {
    delay(10);
    return;
  }
  lastSend = millis();

  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("ERROR: DHT11 read failed; skipping this sample.");
    lcd.clear();
    lcd.print("DHT read error");
    digitalWrite(BUZZER_PIN, LOW);
    return;
  }

  int airQuality = analogRead(GAS_PIN);
  float voltage = readVoltage();
  float current = readCurrent();

  int8_t vibrationX = vibrationSensor.readXData();
  int8_t vibrationY = vibrationSensor.readYData();
  int8_t vibrationZ = vibrationSensor.readZData();

  bool localAlert =
      (temperature > TEMP_THRESHOLD_C) ||
      (airQuality > GAS_THRESHOLD);

  digitalWrite(BUZZER_PIN, localAlert ? HIGH : LOW);
  showStatus(temperature, humidity, airQuality, localAlert);

  Serial.println("----- SERVER SENSOR DATA -----");
  Serial.printf("Temperature: %.2f C\n", temperature);
  Serial.printf("Humidity: %.2f %%\n", humidity);
  Serial.printf("Air quality ADC: %d\n", airQuality);
  Serial.printf("Voltage: %.2f V (calibration required)\n", voltage);
  Serial.printf("Current: %.2f A (calibration required)\n", current);
  Serial.printf("Vibration X/Y/Z: %d, %d, %d\n",
                vibrationX, vibrationY, vibrationZ);
  Serial.printf("Local threshold alert: %s\n", localAlert ? "YES" : "NO");

  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(BACKEND_URL);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-Device-Token", DEVICE_API_TOKEN);
    http.setTimeout(5000);

    String payload = "{";
    payload += "\"device_id\":\"" + String(DEVICE_ID) + "\",";
    payload += "\"temperature\":" + String(temperature, 2) + ",";
    payload += "\"humidity\":" + String(humidity, 2) + ",";
    payload += "\"air_quality\":" + String(airQuality) + ",";
    payload += "\"voltage\":" + String(voltage, 3) + ",";
    payload += "\"current\":" + String(current, 3) + ",";
    payload += "\"vibration_x\":" + String((int)vibrationX) + ",";
    payload += "\"vibration_y\":" + String((int)vibrationY) + ",";
    payload += "\"vibration_z\":" + String((int)vibrationZ) + ",";
    payload += "\"local_alert\":";
    payload += localAlert ? "true" : "false";
    payload += "}";

    int responseCode = http.POST(payload);
    Serial.print("Backend HTTP response: ");
    Serial.println(responseCode);

    if (responseCode > 0) {
      Serial.println(http.getString());
    } else {
      Serial.println("Backend request failed.");
    }
    http.end();
  } else {
    Serial.println("WiFi disconnected; sample not uploaded.");
    WiFi.reconnect();
  }
}
