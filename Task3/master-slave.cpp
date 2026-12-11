#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

// =====================================================
// WIFI CONFIGURATION
// =====================================================

const char* WIFI_SSID = "sixsensetech_dhrn_2.4";
const char* WIFI_PASSWORD = "Binam123@";

// =====================================================
// MQTT BROKER CONFIGURATION
// =====================================================

// Replace this with your Ubuntu laptop's WiFi IP

const char* MQTT_SERVER = "192.168.1.116";

const int MQTT_PORT = 1883;

// =====================================================
// MASTER CONFIGURATION
// =====================================================

#define MASTER_ID 0

#define TOTAL_SLAVES 3

#define NODE_TIMEOUT 10000

// =====================================================
// MQTT OBJECTS
// =====================================================

WiFiClient espClient;

PubSubClient mqtt(espClient);

// =====================================================
// MQTT TOPICS
// =====================================================

const char* TELEMETRY_TOPIC =
    "swarm/node/+/telemetry";

const char* STATUS_TOPIC =
    "swarm/node/+/status";

// =====================================================
// SLAVE INFORMATION
// =====================================================

struct SlaveNode {

    bool online = false;

    unsigned long lastSeen = 0;

    String sensorData = "";

};

SlaveNode slaves[TOTAL_SLAVES + 1];

// =====================================================
// TIMING
// =====================================================

unsigned long lastStatusCheck = 0;

unsigned long lastWiFiAttempt = 0;

unsigned long lastMQTTAttempt = 0;

// =====================================================
// WIFI CONNECTION
// =====================================================

void connectWiFi() {

    if (WiFi.status() == WL_CONNECTED) {
        return;
    }

    Serial.println();

    Serial.println("Connecting to WiFi...");

    WiFi.mode(WIFI_STA);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long start = millis();

    while (WiFi.status() != WL_CONNECTED &&
           millis() - start < 15000) {

        delay(500);

        Serial.print(".");

    }

    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {

        Serial.println("WiFi Connected!");

        Serial.print("Master IP: ");

        Serial.println(WiFi.localIP());

    }

    else {

        Serial.println("WiFi connection failed!");

    }

}

// =====================================================
// DISPLAY SENSOR INFORMATION
// =====================================================

void displaySensorData(int nodeID, String data) {

    Serial.println();

    Serial.println("========================================");

    Serial.println("          SWARM MASTER MONITOR");

    Serial.println("========================================");

    Serial.print("Slave Node: ");

    Serial.println(nodeID);

    // ---------------------------------------------
    // DHT11 NODE
    // ---------------------------------------------

    if (nodeID == 1) {

        float temperature;

        float humidity;

        if (sscanf(
            data.c_str(),
            "DHT11,%f,%f",
            &temperature,
            &humidity
        ) == 2) {

            Serial.println("Sensor: DHT11");

            Serial.print("Temperature: ");

            Serial.print(temperature);

            Serial.println(" C");

            Serial.print("Humidity: ");

            Serial.print(humidity);

            Serial.println(" %");

        }

    }

    // ---------------------------------------------
    // BMP280 NODE
    // ---------------------------------------------

    else if (nodeID == 2) {

        float temperature;

        float pressure;

        float altitude;

        if (sscanf(
            data.c_str(),
            "BMP280,%f,%f,%f",
            &temperature,
            &pressure,
            &altitude
        ) == 3) {

            Serial.println("Sensor: BMP280");

            Serial.print("Temperature: ");

            Serial.print(temperature);

            Serial.println(" C");

            Serial.print("Pressure: ");

            Serial.print(pressure);

            Serial.println(" hPa");

            Serial.print("Altitude: ");

            Serial.print(altitude);

            Serial.println(" m");

        }

    }

    // ---------------------------------------------
    // IR SENSOR NODE
    // ---------------------------------------------

    else if (nodeID == 3) {

        Serial.println("Sensor: IR Obstacle Sensor");

        Serial.print("Obstacle Status: ");

        if (data == "DETECTED") {

            Serial.println("OBSTACLE DETECTED!");

        }

        else {

            Serial.println("CLEAR");

        }

    }

    Serial.println("----------------------------------------");

}

// =====================================================
// MQTT MESSAGE CALLBACK
// =====================================================

void mqttCallback(
    char* topic,
    byte* payload,
    unsigned int length
) {

    String receivedTopic = String(topic);

    String message = "";

    for (unsigned int i = 0; i < length; i++) {

        message += (char)payload[i];

    }

    // Extract node ID from MQTT topic:
    // swarm/node/1/telemetry

    int start = receivedTopic.indexOf("node/") + 5;

    int end = receivedTopic.indexOf("/", start);

    if (start < 5 || end < 0) {
        return;
    }

    int nodeID =
        receivedTopic.substring(start, end).toInt();

    if (nodeID < 1 || nodeID > TOTAL_SLAVES) {
        return;
    }

    // ---------------------------------------------
    // NODE STATUS
    // ---------------------------------------------

    if (receivedTopic.endsWith("/status")) {

        Serial.println();

        Serial.print("SLAVE ");

        Serial.print(nodeID);

        Serial.print(" STATUS: ");

        Serial.println(message);

        if (message == "ONLINE") {

            slaves[nodeID].online = true;

            slaves[nodeID].lastSeen = millis();

        }

        else if (message == "OFFLINE") {

            slaves[nodeID].online = false;

        }

    }

    // ---------------------------------------------
    // SENSOR TELEMETRY
    // ---------------------------------------------

    else if (receivedTopic.endsWith("/telemetry")) {

        slaves[nodeID].online = true;

        slaves[nodeID].lastSeen = millis();

        slaves[nodeID].sensorData = message;

        displaySensorData(nodeID, message);

    }

}

// =====================================================
// MQTT CONNECTION
// =====================================================

void connectMQTT() {

    if (mqtt.connected()) {
        return;
    }

    if (millis() - lastMQTTAttempt < 3000) {
        return;
    }

    lastMQTTAttempt = millis();

    Serial.println();

    Serial.println("Connecting to MQTT Broker...");

    String clientID = "ESP32_SWARM_MASTER";

    if (mqtt.connect(clientID.c_str())) {

        Serial.println("MQTT Connected!");

        // Subscribe to all slave sensor data

        mqtt.subscribe(TELEMETRY_TOPIC);

        // Subscribe to all slave status messages

        mqtt.subscribe(STATUS_TOPIC);

        Serial.println();

        Serial.println("MASTER INITIALIZED");

        Serial.println("Monitoring three slave nodes...");

        Serial.println("----------------------------------------");

    }

    else {

        Serial.print("MQTT Connection Failed: ");

        Serial.println(mqtt.state());

    }

}

// =====================================================
// MONITOR SLAVE CONNECTIONS
// =====================================================

void monitorSlaves() {

    if (millis() - lastStatusCheck < 2000) {
        return;
    }

    lastStatusCheck = millis();

    Serial.println();

    Serial.println("========== SLAVE STATUS ==========");

    int activeNodes = 0;

    for (int i = 1; i <= TOTAL_SLAVES; i++) {

        // Detect timeout

        if (slaves[i].online &&
            millis() - slaves[i].lastSeen > NODE_TIMEOUT) {

            slaves[i].online = false;

            Serial.print("Slave ");

            Serial.print(i);

            Serial.println(" connection timeout!");

        }

        Serial.print("Slave ");

        Serial.print(i);

        Serial.print(": ");

        if (slaves[i].online) {

            Serial.println("ONLINE");

            activeNodes++;

        }

        else {

            Serial.println("OFFLINE");

        }

    }

    Serial.println("----------------------------------");

    Serial.print("Active Nodes: ");

    Serial.print(activeNodes);

    Serial.print("/");

    Serial.println(TOTAL_SLAVES);

    Serial.println("==================================");

}

// =====================================================
// SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();

    Serial.println("========================================");

    Serial.println("       ESP32 SWARM MASTER SYSTEM");

    Serial.println("========================================");

    Serial.println("Node ID: MASTER");

    Serial.println("Role: CENTRAL MONITORING UNIT");

    // Initialize WiFi

    connectWiFi();

    // Configure MQTT

    mqtt.setServer(MQTT_SERVER, MQTT_PORT);

    mqtt.setCallback(mqttCallback);

    mqtt.setBufferSize(512);

    // Connect to MQTT

    connectMQTT();

}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

    // Maintain WiFi connection

    if (WiFi.status() != WL_CONNECTED) {

        connectWiFi();

    }

    // Maintain MQTT connection

    if (WiFi.status() == WL_CONNECTED) {

        if (!mqtt.connected()) {

            connectMQTT();

        }

        else {

            mqtt.loop();

        }

    }

    // Monitor all slave nodes

    monitorSlaves();

    delay(10);

}


//platformio.ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino

monitor_speed = 115200
upload_speed = 921600

lib_deps =
    knolleary/PubSubClient