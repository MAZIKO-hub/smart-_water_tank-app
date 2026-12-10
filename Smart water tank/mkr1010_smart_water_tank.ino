#include <WiFiNINA.h>
#include <ArduinoHttpClient.h>

// ================================================================
// WIFI / SERVER CONFIGURATION
// ================================================================

char ssid[] = "SKILL_ISSUE";
char pass[] = "takedown";

const char SERVER_ADDRESS[] = "192.168.1.193";
const int SERVER_PORT = 3000;


// ================================================================
// PINS
// ================================================================

const int TRIG_PIN = 1;
const int ECHO_PIN = 2;

const int RED_PIN    = 3;
const int YELLOW_PIN = 4;
const int GREEN_PIN  = 5;

// One relay controls BOTH pump and valve
const int PUMP_RELAY_PIN = 6;


// ================================================================
// RELAY
// ================================================================

const int RELAY_ON  = LOW;
const int RELAY_OFF = HIGH;

bool pumpOn = false;


// ================================================================
// TANK CONFIGURATION
// ================================================================

const float TANK_HEIGHT_CM = 14.0;
const float SENSOR_TO_FULL = 2.0;

const float HALF_LIMIT = 0.50;
const float FULL_LIMIT = 0.90;


// ================================================================
// NETWORK CLIENT
// ================================================================

WiFiClient wifiClient;

HttpClient httpClient =
  HttpClient(
    wifiClient,
    SERVER_ADDRESS,
    SERVER_PORT
  );


// ================================================================
// TIMERS
// ================================================================

unsigned long lastCommandCheck = 0;

const unsigned long COMMAND_INTERVAL = 200;


// ================================================================
// PUMP TIMING
// ================================================================

unsigned long pumpStartTime = 0;

const unsigned long PUMP_RUN_TIME = 10000;   // 10 seconds


// ================================================================
// PUMP CYCLE STATE
// ================================================================

// false = pump is OFF / waiting for sensor reading
// true  = pump is currently running

bool pumpCycleRunning = false;


// ================================================================
// SENSOR
// ================================================================

float readDistanceCM() {

  const int SAMPLES = 5;

  float readings[SAMPLES];

  int valid = 0;


  // --------------------------------------------------------------
  // Take 5 ultrasonic readings
  // --------------------------------------------------------------

  for (int i = 0; i < SAMPLES; i++) {

    // Trigger pulse
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);

    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);

    digitalWrite(TRIG_PIN, LOW);


    // Wait for echo
    long duration =
      pulseIn(
        ECHO_PIN,
        HIGH,
        30000
      );


    // Valid echo
    if (duration > 0) {

      readings[valid++] =
        duration * 0.0343 / 2.0;
    }


    delay(30);
  }


  // --------------------------------------------------------------
  // No valid readings
  // --------------------------------------------------------------

  if (valid == 0) {
    return -1;
  }


  // --------------------------------------------------------------
  // Sort readings
  // --------------------------------------------------------------

  for (int i = 1; i < valid; i++) {

    float key = readings[i];

    int j = i - 1;


    while (
      j >= 0 &&
      readings[j] > key
    ) {

      readings[j + 1] =
        readings[j];

      j--;
    }


    readings[j + 1] =
      key;
  }


  // --------------------------------------------------------------
  // Return median
  // --------------------------------------------------------------

  return readings[valid / 2];
}


// ================================================================
// LED CONTROL
// ================================================================

void setLeds(
  bool red,
  bool yellow,
  bool green
) {

  digitalWrite(
    RED_PIN,
    red
  );

  digitalWrite(
    YELLOW_PIN,
    yellow
  );

  digitalWrite(
    GREEN_PIN,
    green
  );
}


// ================================================================
// WIFI CONNECTION
// ================================================================

void connectWiFi() {

  Serial.print("Connecting to Wi-Fi");


  while (
    WiFi.status() != WL_CONNECTED
  ) {

    WiFi.begin(
      ssid,
      pass
    );

    delay(3000);

    Serial.print(".");
  }


  Serial.println();

  Serial.println(
    "Wi-Fi connected."
  );


  Serial.print(
    "MKR1010 IP address: "
  );

  Serial.println(
    WiFi.localIP()
  );
}


// ================================================================
// SEND READING TO NODE SERVER
// ================================================================

void sendReading(
  float distance,
  float depth,
  float fraction
) {

  if (
    WiFi.status() != WL_CONNECTED
  ) {

    Serial.println(
      "Wi-Fi disconnected."
    );

    connectWiFi();

    return;
  }


  String json = "{";


  json += "\"sensor1\":";

  json += String(
    depth,
    1
  );


  json += ",\"sensor2\":";

  json += String(
    fraction * 100.0,
    0
  );


  json += ",\"distance\":";

  json += String(
    distance,
    1
  );


  json += ",\"pumpOn\":";

  json += pumpOn
          ? "true"
          : "false";


  json += "}";


  Serial.print(
    "Sending: "
  );

  Serial.println(
    json
  );


  httpClient.beginRequest();

  httpClient.post(
    "/api/readings"
  );


  httpClient.sendHeader(
    "Content-Type",
    "application/json"
  );


  httpClient.sendHeader(
    "Content-Length",
    json.length()
  );


  httpClient.beginBody();

  httpClient.print(
    json
  );

  httpClient.endRequest();


  int statusCode =
    httpClient.responseStatusCode();


  Serial.print(
    "Server response: "
  );

  Serial.println(
    statusCode
  );


  httpClient.stop();
}


// ================================================================
// CHECK SERVER COMMANDS
// ================================================================

void checkForCommands() {

  if (
    WiFi.status() != WL_CONNECTED
  ) {

    return;
  }


  httpClient.get(
    "/api/commands"
  );


  int statusCode =
    httpClient.responseStatusCode();


  if (
    statusCode != 200
  ) {

    httpClient.stop();

    return;
  }


  String response =
    httpClient.responseBody();


  httpClient.stop();


  Serial.print(
    "Command response: "
  );

  Serial.println(
    response
  );


  // ==============================================================
  // MANUAL PUMP ON
  // ==============================================================

  if (
    response.indexOf(
      "\"actuator\":\"actuator1\""
    ) >= 0
  ) {

    if (
      response.indexOf(
        "\"state\":\"on\""
      ) >= 0
    ) {

      pumpOn = true;

      pumpCycleRunning = true;

      pumpStartTime =
        millis();


      digitalWrite(
        PUMP_RELAY_PIN,
        RELAY_ON
      );


      Serial.println();
      Serial.println(
        "Remote command: PUMP ON"
      );

      Serial.println(
        "10-second timer started."
      );
    }


    // ============================================================
    // MANUAL PUMP OFF
    // ============================================================

    else if (
      response.indexOf(
        "\"state\":\"off\""
      ) >= 0
    ) {

      pumpOn = false;

      pumpCycleRunning = false;


      digitalWrite(
        PUMP_RELAY_PIN,
        RELAY_OFF
      );


      Serial.println();

      Serial.println(
        "Remote command: PUMP OFF"
      );
    }
  }
}


// ================================================================
// START 10-SECOND PUMP CYCLE
// ================================================================

void startPumpCycle() {

  pumpOn = true;

  pumpCycleRunning = true;

  pumpStartTime =
    millis();


  // ACTIVE-LOW RELAY
  // LOW = ON

  digitalWrite(
    PUMP_RELAY_PIN,
    RELAY_ON
  );


  Serial.println();

  Serial.println(
    "================================"
  );

  Serial.println(
    "VALID SENSOR READING!"
  );

  Serial.println(
    "Starting pump + valve."
  );

  Serial.println(
    "Pump will run for 10 seconds."
  );

  Serial.println(
    "================================"
  );
}


// ================================================================
// STOP 10-SECOND PUMP CYCLE
// ================================================================

void stopPumpCycle() {

  pumpOn = false;

  pumpCycleRunning = false;


  // ACTIVE-LOW RELAY
  // HIGH = OFF

  digitalWrite(
    PUMP_RELAY_PIN,
    RELAY_OFF
  );


  Serial.println();

  Serial.println(
    "================================"
  );

  Serial.println(
    "10 seconds complete."
  );

  Serial.println(
    "Pump + valve OFF."
  );

  Serial.println(
    "Ready for next sensor check."
  );

  Serial.println(
    "================================"
  );
}


// ================================================================
// SETUP
// ================================================================

void setup() {

  Serial.begin(9600);


  unsigned long start =
    millis();


  while (
    !Serial &&
    millis() - start < 3000
  ) {
    ;
  }


  // ==============================================================
  // PIN MODES
  // ==============================================================

  pinMode(
    TRIG_PIN,
    OUTPUT
  );


  pinMode(
    ECHO_PIN,
    INPUT
  );


  pinMode(
    RED_PIN,
    OUTPUT
  );


  pinMode(
    YELLOW_PIN,
    OUTPUT
  );


  pinMode(
    GREEN_PIN,
    OUTPUT
  );


  pinMode(
    PUMP_RELAY_PIN,
    OUTPUT
  );


  // ==============================================================
  // SAFE STARTUP
  // ==============================================================

  // ACTIVE-LOW RELAY
  // HIGH = OFF

  digitalWrite(
    PUMP_RELAY_PIN,
    RELAY_OFF
  );


  setLeds(
    false,
    false,
    false
  );


  Serial.println();

  Serial.println(
    "================================"
  );

  Serial.println(
    " SMART WATER TANK"
  );

  Serial.println(
    " 10-SECOND PUMP CYCLE"
  );

  Serial.println(
    " ACTIVE-LOW RELAY"
  );

  Serial.println(
    "================================"
  );


  connectWiFi();
}


// ================================================================
// MAIN LOOP
// ================================================================

void loop() {

  // ==============================================================
  // IMPORTANT:
  //
  // If the pump is running, DO NOT perform another sensor reading.
  // DO NOT start another cycle.
  //
  // Just wait until 10 seconds have passed.
  // ==============================================================

  if (pumpCycleRunning) {

    unsigned long elapsed =
      millis() - pumpStartTime;


    // Print elapsed time every second
    static unsigned long lastTimerPrint = 0;


    if (
      millis() - lastTimerPrint >= 1000
    ) {

      lastTimerPrint = millis();


      Serial.print(
        "PUMP RUNNING - "
      );

      Serial.print(
        elapsed / 1000
      );

      Serial.println(
        " seconds"
      );
    }


    // ------------------------------------------------------------
    // 10 seconds completed
    // ------------------------------------------------------------

    if (
      elapsed >= PUMP_RUN_TIME
    ) {

      stopPumpCycle();
    }


    // IMPORTANT:
    // Do not do anything else while pump is running.

    return;
  }


  // ==============================================================
  // PUMP IS OFF
  // ==============================================================
  //
  // We can now check remote commands.
  // ==============================================================

  if (
    millis() - lastCommandCheck >=
    COMMAND_INTERVAL
  ) {

    lastCommandCheck =
      millis();

    checkForCommands();
  }


  // ==============================================================
  // TAKE SENSOR READING
  // ==============================================================

  float distance =
    readDistanceCM();


  // ==============================================================
  // INVALID READING
  // ==============================================================

  if (
    distance < 0
  ) {

    pumpOn = false;


    digitalWrite(
      PUMP_RELAY_PIN,
      RELAY_OFF
    );


    setLeds(
      false,
      false,
      false
    );


    Serial.println();

    Serial.println(
      "No valid echo."
    );

    Serial.println(
      "Pump remains OFF."
    );


    delay(500);

    return;
  }


  // ==============================================================
  // VALID READING
  // ==============================================================

  Serial.println();

  Serial.println(
    "VALID ULTRASONIC READING!"
  );


  Serial.print(
    "Distance: "
  );

  Serial.print(
    distance,
    1
  );

  Serial.println(
    " cm"
  );


  // ==============================================================
  // CALCULATE WATER DEPTH
  // ==============================================================

  float depth =
    (
      SENSOR_TO_FULL +
      TANK_HEIGHT_CM
    )
    - distance;


  depth =
    constrain(
      depth,
      0.0,
      TANK_HEIGHT_CM
    );


  // ==============================================================
  // CALCULATE WATER LEVEL
  // ==============================================================

  float fraction =
    depth /
    TANK_HEIGHT_CM;


  float percentage =
    fraction *
    100.0;


  Serial.print(
    "Water depth: "
  );

  Serial.print(
    depth,
    1
  );

  Serial.println(
    " cm"
  );


  Serial.print(
    "Water level: "
  );

  Serial.print(
    percentage,
    0
  );

  Serial.println(
    "%"
  );


  // ==============================================================
  // LED INDICATOR
  // ==============================================================

  if (
    fraction < HALF_LIMIT
  ) {

    // Less than 50%
    // RED

    setLeds(
      true,
      false,
      false
    );
  }


  else if (
    fraction < FULL_LIMIT
  ) {

    // 50% - 89%
    // YELLOW

    setLeds(
      false,
      true,
      false
    );
  }


  else {

    // 90%+
    // GREEN

    setLeds(
      false,
      false,
      true
    );
  }


  // ==============================================================
  // SEND VALID READING TO SERVER
  // ==============================================================

  sendReading(
    distance,
    depth,
    fraction
  );


  // ==============================================================
  // START 10-SECOND PUMP CYCLE
  // ==============================================================

  startPumpCycle();
}