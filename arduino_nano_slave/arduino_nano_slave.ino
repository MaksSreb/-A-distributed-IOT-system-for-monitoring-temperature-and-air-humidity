/**
 * @file arduino_nano_slave.ino
 * @brief Slave sensor node for a dual-board IoT weather monitoring system.
 *
 * Reads ambient temperature and humidity from a DHT22 sensor and periodically
 * transmits the measurements to the Arduino UNO R4 WiFi master server via HTTP GET.
 */

#include <WiFi.h>
#include <DHT.h>
#include <cmath>

// ============================================================================
// Network & Master Server Configuration
// ============================================================================

const char* WIFI_SSID = "YOUR_WIFI_SSID"; // Replace with your Wi-Fi network name
// const char* WIFI_PASS = "YOUR_WIFI_PASSWORD"; // Uncomment if your network requires a password

// IP address of the Arduino UNO R4 WiFi master node (printed in its Serial Monitor)
const char* MASTER_HOST_IP = "192.168.0.104";
constexpr uint16_t MASTER_PORT = 80;

// ============================================================================
// Hardware Pin Definitions & Timing Constants
// ============================================================================

constexpr uint8_t DHT_PIN = 2;
constexpr uint8_t DHT_TYPE = DHT22;

// Intentional backoff & polling delays (milliseconds)
constexpr unsigned long SEND_INTERVAL_MS       = 6000UL; // Normal telemetry interval (offset from Master's 5s)
constexpr unsigned long SERVER_RETRY_DELAY_MS  = 5000UL; // Backoff when Master server is unreachable
constexpr unsigned long SENSOR_RETRY_DELAY_MS  = 2000UL; // Backoff when DHT22 read fails
constexpr unsigned long WIFI_RETRY_DELAY_MS    = 500UL;
constexpr unsigned long HTTP_TIMEOUT_MS        = 2000UL;

constexpr int WIFI_MAX_RETRIES = 30; // 30 * 500 ms = 15 seconds timeout

// ============================================================================
// Global Objects
// ============================================================================

DHT dht(DHT_PIN, DHT_TYPE);

// ============================================================================
// Function Prototypes
// ============================================================================

void connectToWiFi();
void ensureWiFiConnected();

// ============================================================================
// Setup & Main Loop
// ============================================================================

void setup() {
  Serial.begin(115200);
  dht.begin();

  connectToWiFi();
}

void loop() {
  ensureWiFiConnected();

  const float temperature = dht.readTemperature();
  const float humidity = dht.readHumidity();

  if (std::isnan(temperature) || std::isnan(humidity)) {
    Serial.println("Warning: Failed to read from DHT22 sensor.");
    delay(SENSOR_RETRY_DELAY_MS);
    return;
  }

  Serial.printf("Temperature: %.2f C, Humidity: %.2f %%\n", temperature, humidity);

  WiFiClient client;
  if (!client.connect(MASTER_HOST_IP, MASTER_PORT)) {
    Serial.println("Error: Could not connect to Master server.");
    delay(SERVER_RETRY_DELAY_MS);
    return;
  }

  // Build and send HTTP GET request
  String url = "/update?temp=" + String(temperature, 2) + "&hum=" + String(humidity, 2);
  client.print(String("GET ") + url + " HTTP/1.1\r\n" +
               "Host: " + MASTER_HOST_IP + "\r\n" +
               "Connection: close\r\n\r\n");

  // Drain server response cleanly before closing the socket
  unsigned long responseStartMs = millis();
  while (client.connected() && (millis() - responseStartMs < HTTP_TIMEOUT_MS)) {
    while (client.available()) {
      client.read();
      responseStartMs = millis();
    }
  }

  client.stop();
  delay(SEND_INTERVAL_MS);
}

// ============================================================================
// Helper Functions
// ============================================================================

/**
 * @brief Connects to the configured Wi-Fi network with a bounded retry timeout.
 */
void connectToWiFi() {
  Serial.print("Connecting to Wi-Fi");
  WiFi.begin(WIFI_SSID); // Use WiFi.begin(WIFI_SSID, WIFI_PASS) for password-protected networks

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < WIFI_MAX_RETRIES) {
    delay(WIFI_RETRY_DELAY_MS);
    Serial.print(".");
    attempts++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi connected. Local IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi connection failed.");
  }
}

/**
 * @brief Reconnects to Wi-Fi automatically if the connection was dropped.
 */
void ensureWiFiConnected() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi connection lost. Reconnecting...");
    WiFi.disconnect();
    connectToWiFi();
  }
}
