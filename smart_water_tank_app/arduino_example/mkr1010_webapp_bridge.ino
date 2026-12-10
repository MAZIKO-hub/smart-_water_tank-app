/*
  mkr1010_webapp_bridge.ino

  Reference sketch showing how the MKR WiFi 1010 talks to the Node.js
  server in this project:
    - POSTs sensor readings to /api/readings every READING_INTERVAL_MS
    - Polls /api/commands every COMMAND_POLL_MS and acts on any actuator
      commands the dashboard queued

  Libraries needed (Library Manager):
    - WiFiNINA          (board support, already ships with MKR1010 core)
    - ArduinoHttpClient (Arduino Libraries -> "ArduinoHttpClient")
    - Arduino_JSON      (for building/parsing small JSON payloads)

  Replace SENSOR/ACTUATOR reading & writing with your real sensor and
  actuator code — this sketch only shows the networking + web app side.
*/

#include <SPI.h>
#include <WiFiNINA.h>
#include <ArduinoHttpClient.h>
#include <Arduino_JSON.h>

// ---- WiFi + server config ------------------------------------------
char ssid[] = "YOUR_WIFI_SSID";
char pass[] = "YOUR_WIFI_PASSWORD";

// If the Node server is running on your laptop, use that laptop's LAN IP
// (not "localhost" — the board is a separate device on the network).
// Find it with `ipconfig` (Windows) or `ifconfig`/`ip a` (Mac/Linux).
char serverAddress[] = "192.168.1.50";
int serverPort = 3000;

WiFiClient wifi;
HttpClient httpClient = HttpClient(wifi, serverAddress, serverPort);

// ---- pins (placeholders — wire up to your actual components) --------
const int SENSOR1_PIN = A0;
const int SENSOR2_PIN = A1;
const int ACTUATOR1_PIN = 2;
const int ACTUATOR2_PIN = 3;

// ---- timing -----------------------------------------------------------
unsigned long lastReadingPost = 0;
unsigned long lastCommandPoll = 0;
const unsigned long READING_INTERVAL_MS = 2000;
const unsigned long COMMAND_POLL_MS = 2000;

void setup() {
  Serial.begin(9600);

  pinMode(ACTUATOR1_PIN, OUTPUT);
  pinMode(ACTUATOR2_PIN, OUTPUT);

  connectToWiFi();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi();
  }

  unsigned long now = millis();

  if (now - lastReadingPost >= READING_INTERVAL_MS) {
    lastReadingPost = now;
    postReading();
  }

  if (now - lastCommandPoll >= COMMAND_POLL_MS) {
    lastCommandPoll = now;
    pollCommands();
  }
}

void connectToWiFi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  while (WiFi.begin(ssid, pass) != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("\nConnected. IP: " + WiFi.localIP().toString());
}

// Reads the two sensors and POSTs them to /api/readings as JSON.
void postReading() {
  // --- replace with real sensor reads ---
  float sensor1Value = analogRead(SENSOR1_PIN);
  float sensor2Value = analogRead(SENSOR2_PIN);
  // ----------------------------------------

  JSONVar payload;
  payload["sensor1"] = sensor1Value;
  payload["sensor2"] = sensor2Value;
  String body = JSON.stringify(payload);

  httpClient.beginRequest();
  httpClient.post("/api/readings");
  httpClient.sendHeader("Content-Type", "application/json");
  httpClient.sendHeader("Content-Length", body.length());
  httpClient.beginBody();
  httpClient.print(body);
  httpClient.endRequest();

  int statusCode = httpClient.responseStatusCode();
  httpClient.responseBody(); // consume/discard response
  Serial.print("POST /api/readings -> ");
  Serial.println(statusCode);
}

// Polls /api/commands, which returns a JSON array of queued commands
// like [{"actuator":"actuator1","state":"on"}] and then clears server-side.
void pollCommands() {
  httpClient.get("/api/commands");

  int statusCode = httpClient.responseStatusCode();
  String response = httpClient.responseBody();

  if (statusCode != 200) {
    Serial.print("GET /api/commands failed -> ");
    Serial.println(statusCode);
    return;
  }

  JSONVar commands = JSON.parse(response);
  if (JSON.typeof(commands) == "undefined") return;

  for (int i = 0; i < commands.length(); i++) {
    String actuator = (const char*) commands[i]["actuator"];
    String state = (const char*) commands[i]["state"];
    applyCommand(actuator, state);
  }
}

void applyCommand(String actuator, String state) {
  int pin = -1;
  if (actuator == "actuator1") pin = ACTUATOR1_PIN;
  else if (actuator == "actuator2") pin = ACTUATOR2_PIN;
  if (pin == -1) return;

  digitalWrite(pin, state == "on" ? HIGH : LOW);
  Serial.println(actuator + " -> " + state);
}
