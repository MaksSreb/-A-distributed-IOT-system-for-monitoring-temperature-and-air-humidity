/**
 * @file arduino_uno_master.ino
 * @brief Master node for a dual-board IoT weather monitoring system (Arduino UNO R4 WiFi).
 *
 * Reads local temperature and humidity from a DHT22 sensor, receives remote
 * sensor data from an Arduino Nano 33 IoT slave node via HTTP GET requests,
 * displays live metrics on a 16x2 LCD Keypad Shield, and logs threshold-exceeding
 * changes as CSV over Serial with NTP timestamps (automatic CET/CEST DST adjustment).
 */

#include <WiFiS3.h>
#include <LiquidCrystal.h>
#include <DHT.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <cmath>

// ============================================================================
// Network Configuration
// ============================================================================

char wifiSsid[] = "YOUR_WIFI_SSID"; // Replace with your Wi-Fi network name
// char wifiPass[] = "YOUR_WIFI_PASSWORD"; // Uncomment if your network requires a password

// ============================================================================
// Hardware Pin Definitions & Constants
// ============================================================================

// LCD Keypad Shield (DFR0009)
constexpr uint8_t LCD_RS_PIN = 8;
constexpr uint8_t LCD_EN_PIN = 9;
constexpr uint8_t LCD_D4_PIN = 4;
constexpr uint8_t LCD_D5_PIN = 5;
constexpr uint8_t LCD_D6_PIN = 6;
constexpr uint8_t LCD_D7_PIN = 7;
constexpr uint8_t BUTTON_ADC_PIN = A0;

// Local Temperature & Humidity Sensor (DF-SEN0137 / DHT22)
constexpr uint8_t DHT_PIN = 2;
constexpr uint8_t DHT_TYPE = DHT22;

// Timing Intervals (milliseconds)
constexpr unsigned long MEASUREMENT_INTERVAL_MS = 5000UL;
constexpr unsigned long DST_UPDATE_INTERVAL_MS  = 3600000UL; // 1 hour
constexpr unsigned long BUTTON_DEBOUNCE_MS      = 200UL;

// Wi-Fi Connection Parameters
constexpr int WIFI_MAX_RETRIES = 30; // 30 * 500 ms = 15 seconds timeout
constexpr unsigned long WIFI_RETRY_DELAY_MS = 500UL;

// Sensitivity Adjustment Steps
constexpr float TEMP_THRESHOLD_STEP = 0.1f;
constexpr float HUM_THRESHOLD_STEP  = 1.0f;

enum class ShieldButton {
  RIGHT,
  UP,
  DOWN,
  LEFT,
  NONE
};

// ============================================================================
// Global Objects & State Variables
// ============================================================================

LiquidCrystal lcd(LCD_RS_PIN, LCD_EN_PIN, LCD_D4_PIN, LCD_D5_PIN, LCD_D6_PIN, LCD_D7_PIN);
DHT dht(DHT_PIN, DHT_TYPE);

WiFiServer server(80);
WiFiUDP ntpUdp;
NTPClient timeClient(ntpUdp, "pool.ntp.org", 0, 60000); // Offset updated dynamically for CET/CEST

// Current sensor readings (Master = UNO R4, Slave = Nano 33 IoT)
float tempUno  = 0.0f;
float humUno   = 0.0f;
float tempNano = 0.0f;
float humNano  = 0.0f;

// Previous sensor readings used for change detection
float prevTempUno  = 0.0f;
float prevHumUno   = 0.0f;
float prevTempNano = 0.0f;
float prevHumNano  = 0.0f;

// Minimum delta required to trigger a CSV log entry
float tempThreshold = 0.0f;
float humThreshold  = 0.0f;

unsigned long measurementCount = 0;

// ============================================================================
// Function Prototypes
// ============================================================================

void connectToWiFi();
ShieldButton readLcdButton();
void handleButtons();
void readLocalSensor();
void handleHttpClient();
void updateLcdDisplay();
void checkAndLogChanges();
bool isLeapYear(int year);
bool isDST(int day, int month, int weekday);
void updateTimezone();

// ============================================================================
// Setup & Main Loop
// ============================================================================

void setup() {
  Serial.begin(9600);
  dht.begin();
  lcd.begin(16, 2);

  connectToWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    server.begin();
    timeClient.begin();
    updateTimezone();

    Serial.print("Server IP address: ");
    Serial.println(WiFi.localIP());
  }

  // CSV log header for data analysis / plotting
  Serial.println("timestamp;label;measurement_id;temp_uno;hum_uno;temp_nano;hum_nano");
}

void loop() {
  static unsigned long lastMeasurementMs = 0;
  static unsigned long lastDstUpdateMs = 0;
  const unsigned long now = millis();

  // 1. Non-blocking UI and network handling
  handleButtons();
  handleHttpClient();

  // 2. Periodic sensor polling, display refresh, and change logging
  if (now - lastMeasurementMs >= MEASUREMENT_INTERVAL_MS) {
    lastMeasurementMs = now;
    readLocalSensor();
    updateLcdDisplay();
    checkAndLogChanges();
    measurementCount++;
  }

  // 3. Periodic Daylight Saving Time (DST) synchronization
  if (WiFi.status() == WL_CONNECTED && (now - lastDstUpdateMs >= DST_UPDATE_INTERVAL_MS)) {
    lastDstUpdateMs = now;
    updateTimezone();
  }
}

// ============================================================================
// Core Functions
// ============================================================================

/**
 * @brief Connects to an open Wi-Fi network with a bounded retry timeout.
 */
void connectToWiFi() {
  lcd.clear();
  lcd.print("Connecting WiFi");
  Serial.print("Connecting to Wi-Fi");

  WiFi.begin(wifiSsid); // Use WiFi.begin(wifiSsid, wifiPass) for password-protected networks

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < WIFI_MAX_RETRIES) {
    delay(WIFI_RETRY_DELAY_MS);
    Serial.print(".");
    attempts++;
  }
  Serial.println();

  lcd.clear();
  if (WiFi.status() == WL_CONNECTED) {
    lcd.print("WiFi Connected");
    Serial.println("Wi-Fi connected.");
  } else {
    lcd.print("WiFi Error");
    Serial.println("Wi-Fi connection failed.");
  }
  delay(1000);
}

/**
 * @brief Reads the analog resistor ladder on the LCD shield and maps it to a button.
 */
ShieldButton readLcdButton() {
  const int adcValue = analogRead(BUTTON_ADC_PIN);
  if (adcValue < 50)  return ShieldButton::RIGHT;
  if (adcValue < 350) return ShieldButton::UP;
  if (adcValue < 550) return ShieldButton::DOWN;
  if (adcValue < 750) return ShieldButton::LEFT;
  return ShieldButton::NONE;
}

/**
 * @brief Adjusts temperature and humidity change thresholds using shield buttons.
 */
void handleButtons() {
  static unsigned long lastPressMs = 0;
  if (millis() - lastPressMs < BUTTON_DEBOUNCE_MS) {
    return;
  }

  const ShieldButton button = readLcdButton();
  if (button == ShieldButton::NONE) {
    return;
  }

  switch (button) {
    case ShieldButton::UP:
      tempThreshold += TEMP_THRESHOLD_STEP;
      Serial.print("Threshold updated -> Temp: ");
      Serial.println(tempThreshold, 2);
      break;

    case ShieldButton::DOWN:
      tempThreshold -= TEMP_THRESHOLD_STEP;
      if (tempThreshold < 0.05f) tempThreshold = 0.0f;
      Serial.print("Threshold updated -> Temp: ");
      Serial.println(tempThreshold, 2);
      break;

    case ShieldButton::RIGHT:
      humThreshold += HUM_THRESHOLD_STEP;
      Serial.print("Threshold updated -> Hum: ");
      Serial.println(humThreshold, 2);
      break;

    case ShieldButton::LEFT:
      humThreshold -= HUM_THRESHOLD_STEP;
      if (humThreshold < 0.5f) humThreshold = 0.0f;
      Serial.print("Threshold updated -> Hum: ");
      Serial.println(humThreshold, 2);
      break;

    case ShieldButton::NONE:
      break;
  }

  lastPressMs = millis();
}

/**
 * @brief Reads temperature and humidity from the local DHT22 sensor, ignoring NaN errors.
 */
void readLocalSensor() {
  const float temperature = dht.readTemperature();
  const float humidity = dht.readHumidity();

  if (!isnan(temperature) && !isnan(humidity)) {
    tempUno = temperature;
    humUno = humidity;
  } else {
    Serial.println("Warning: Failed to read from local DHT22 sensor.");
  }
}

/**
 * @brief Processes incoming HTTP requests from the Slave node or web browsers.
 *        Expected Slave endpoint: GET /update?temp=23.5&hum=45.2
 */
void handleHttpClient() {
  WiFiClient client = server.available();
  if (!client) {
    return;
  }

  const String requestLine = client.readStringUntil('\r');

  while (client.available()) {
    client.read();
  }

  if (requestLine.indexOf("GET /update?") >= 0) {
    const int tempIdx  = requestLine.indexOf("temp=");
    const int ampIdx   = requestLine.indexOf("&", tempIdx);
    const int humIdx   = requestLine.indexOf("hum=");
    const int spaceIdx = requestLine.indexOf(" ", humIdx);

    if (tempIdx != -1 && ampIdx != -1 && humIdx != -1 && spaceIdx != -1) {
      tempNano = requestLine.substring(tempIdx + 5, ampIdx).toFloat();
      humNano  = requestLine.substring(humIdx + 4, spaceIdx).toFloat();
    }
  }

  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: text/html; charset=UTF-8");
  client.println("Connection: close");
  client.println();
  client.println("<!DOCTYPE HTML><html><head><title>IoT Weather Station</title></head><body>");
  client.println("<h2>Arduino UNO R4 WiFi (Master)</h2>");
  client.println("Temperature: " + String(tempUno, 1) + " &deg;C<br>");
  client.println("Humidity: " + String(humUno, 1) + " %<br>");
  client.println("<h2>Arduino NANO 33 IoT (Slave)</h2>");
  client.println("Temperature: " + String(tempNano, 1) + " &deg;C<br>");
  client.println("Humidity: " + String(humNano, 1) + " %<br>");
  client.println("</body></html>");

  client.stop();
}

/**
 * @brief Updates the 16x2 LCD with Master (M) and Slave (S) readings.
 */
void updateLcdDisplay() {
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("M: T:");
  lcd.print(tempUno, 1);
  lcd.print("C H:");
  lcd.print(humUno, 0);
  lcd.print("%");

  lcd.setCursor(0, 1);
  lcd.print("S: T:");
  lcd.print(tempNano, 1);
  lcd.print("C H:");
  lcd.print(humNano, 0);
  lcd.print("%");
}

/**
 * @brief Logs a semicolon-delimited CSV row over Serial whenever any metric
 *        changes beyond its configured threshold.
 */
void checkAndLogChanges() {
  if (WiFi.status() == WL_CONNECTED) {
    timeClient.update();
  }

  const bool hasChanged =
      (std::fabs(tempUno - prevTempUno) > tempThreshold) ||
      (std::fabs(humUno - prevHumUno) > humThreshold) ||
      (std::fabs(tempNano - prevTempNano) > tempThreshold) ||
      (std::fabs(humNano - prevHumNano) > humThreshold);

  if (hasChanged) {
    Serial.print(timeClient.getFormattedTime());
    Serial.print(";measurement;");
    Serial.print(measurementCount);
    Serial.print(";tempUNO;");
    Serial.print(tempUno, 2);
    Serial.print(";humUNO;");
    Serial.print(humUno, 2);
    Serial.print(";tempNANO;");
    Serial.print(tempNano, 2);
    Serial.print(";humNANO;");
    Serial.println(humNano, 2);
  }

  prevTempUno  = tempUno;
  prevHumUno   = humUno;
  prevTempNano = tempNano;
  prevHumNano  = humNano;
}

// ============================================================================
// Timezone & Daylight Saving Time (EU / Poland) Helpers
// ============================================================================

bool isLeapYear(int year) {
  return ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0));
}

bool isDST(int day, int month, int weekday) {
  if (month < 3 || month > 10) return false;
  if (month > 3 && month < 10) return true;

  const int lastSunday = 31 - ((5 + weekday + 31 - day) % 7);
  if (month == 3) return day >= lastSunday;
  if (month == 10) return day < lastSunday;
  return false;
}

void updateTimezone() {
  timeClient.update();

  const unsigned long epochTime = timeClient.getEpochTime();
  long days = epochTime / 86400L;
  const int weekday = (days + 4) % 7;

  int year = 1970;
  while (days >= (isLeapYear(year) ? 366 : 365)) {
    days -= (isLeapYear(year) ? 366 : 365);
    year++;
  }

  const int monthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int month = 0;
  for (; month < 12; month++) {
    int monthLength = monthDays[month];
    if (month == 1 && isLeapYear(year)) {
      monthLength++;
    }
    if (days < monthLength) {
      break;
    }
    days -= monthLength;
  }

  const int day = days + 1;
  month += 1;

  const int utcOffsetSeconds = isDST(day, month, weekday) ? 7200 : 3600;
  timeClient.setTimeOffset(utcOffsetSeconds);
}
