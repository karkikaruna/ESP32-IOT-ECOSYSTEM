#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <cstring>

// =====================================================
// 1. WIFI ACCESS POINT CONFIGURATION
// =====================================================

const char* AP_SSID = "ESP32_SENSOR_MONITOR";
const char* AP_PASSWORD = "12345678";

#define WIFI_CHANNEL 6

WebServer server(80);


// =====================================================
// 2. SENSOR DATA PACKET
// =====================================================

// IMPORTANT:
// This structure must be identical to the transmitter.

typedef struct __attribute__((packed)) {

    uint32_t sequence;

    float humidity;
    float dhtTemperature;

    float bmpTemperature;
    float pressure;

    uint16_t gasRaw;
    uint16_t soilRaw;

    uint8_t soilPercent;

    bool obstacle;

    bool dhtValid;
    bool bmpValid;

    float altitude;

} SensorPacket;


// =====================================================
// 3. GLOBAL VARIABLES
// =====================================================

SensorPacket receivedData = {};

volatile bool dataReceived = false;

volatile uint32_t receivedPackets = 0;

volatile uint32_t lastPacketTime = 0;

portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;


// =====================================================
// 4. RECEIVE ESP-NOW DATA
// =====================================================

// Arduino ESP32 Core 2.x callback signature.

void onDataReceived(
    const uint8_t* mac,
    const uint8_t* incomingData,
    int len
) {

    if (len != sizeof(SensorPacket)) {
        return;
    }

    SensorPacket tempData;

    memcpy(
        &tempData,
        incomingData,
        sizeof(SensorPacket)
    );

    portENTER_CRITICAL(&dataMux);

    memcpy(
        &receivedData,
        &tempData,
        sizeof(SensorPacket)
    );

    receivedPackets++;

    lastPacketTime = millis();

    dataReceived = true;

    portEXIT_CRITICAL(&dataMux);
}


// =====================================================
// 5. DASHBOARD HTML
// =====================================================

const char MAIN_page[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html>

<head>

    <meta charset="UTF-8">

    <meta name="viewport"
          content="width=device-width, initial-scale=1.0">

    <title>ESP32 Wireless Sensor Dashboard</title>

    <style>

        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
        }

        body {
            font-family: Arial, sans-serif;
            background: #f1f5f9;
            color: #1e293b;
            padding: 20px;
        }

        .container {
            max-width: 1000px;
            margin: auto;
        }

        header {
            background: #0f172a;
            color: white;
            padding: 25px;
            border-radius: 15px;
            margin-bottom: 25px;
        }

        header h1 {
            font-size: 25px;
            margin-bottom: 8px;
        }

        header p {
            color: #cbd5e1;
            font-size: 14px;
        }

        .status-section {
            display: flex;
            flex-wrap: wrap;
            gap: 15px;
            margin-bottom: 25px;
        }

        .status-box {
            flex: 1;
            min-width: 180px;
            background: white;
            padding: 18px;
            border-radius: 12px;
            box-shadow: 0 2px 8px rgba(0,0,0,0.05);
        }

        .status-box h3 {
            font-size: 13px;
            color: #64748b;
            margin-bottom: 10px;
        }

        .status-value {
            font-size: 18px;
            font-weight: bold;
        }

        .grid {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
            gap: 18px;
        }

        .card {
            background: white;
            padding: 25px;
            border-radius: 15px;
            box-shadow: 0 2px 10px rgba(0,0,0,0.05);
            border-top: 4px solid #2563eb;
        }

        .card h2 {
            font-size: 16px;
            color: #64748b;
            margin-bottom: 18px;
        }

        .value {
            font-size: 32px;
            font-weight: bold;
            color: #0f172a;
        }

        .unit {
            font-size: 15px;
            color: #64748b;
        }

        .obstacle-card {
            border-top-color: #dc2626;
        }

        .pressure-card {
            border-top-color: #0d9488;
        }

        .temperature-card {
            border-top-color: #ea580c;
        }

        .altitude-card {
            border-top-color: #7c3aed;
        }

        .obstacle-status {
            font-size: 22px;
            font-weight: bold;
            margin-top: 10px;
        }

        .detected {
            color: #dc2626;
        }

        .clear {
            color: #16a34a;
        }

        .footer {
            text-align: center;
            margin-top: 30px;
            color: #64748b;
            font-size: 13px;
        }

        @media(max-width: 500px) {

            body {
                padding: 10px;
            }

            header h1 {
                font-size: 20px;
            }

            .value {
                font-size: 27px;
            }

        }

    </style>

</head>

<body>

<div class="container">

    <header>

        <h1>ESP32 Wireless Sensor Dashboard</h1>

        <p>ESP-NOW Communication | Real-Time Monitoring</p>

    </header>


    <div class="status-section">

        <div class="status-box">

            <h3>Connection Status</h3>

            <div class="status-value" id="connection">
                Waiting for data...
            </div>

        </div>


        <div class="status-box">

            <h3>Received Packets</h3>

            <div class="status-value" id="packets">
                0
            </div>

        </div>


        <div class="status-box">

            <h3>Sequence Number</h3>

            <div class="status-value" id="sequence">
                --
            </div>

        </div>

    </div>


    <div class="grid">

        <!-- IR SENSOR -->

        <div class="card obstacle-card">

            <h2>IR Obstacle Detection</h2>

            <div class="obstacle-status" id="obstacle">
                Waiting...
            </div>

        </div>


        <!-- BMP280 TEMPERATURE -->

        <div class="card temperature-card">

            <h2>BMP280 Temperature</h2>

            <div class="value">

                <span id="temperature">--</span>

                <span class="unit">°C</span>

            </div>

        </div>


        <!-- PRESSURE -->

        <div class="card pressure-card">

            <h2>Atmospheric Pressure</h2>

            <div class="value">

                <span id="pressure">--</span>

                <span class="unit">hPa</span>

            </div>

        </div>


        <!-- ALTITUDE -->

        <div class="card altitude-card">

            <h2>Estimated Altitude</h2>

            <div class="value">

                <span id="altitude">--</span>

                <span class="unit">m</span>

            </div>

        </div>

    </div>


    <div class="footer">

        <p>ESP32 Receiver | ESP-NOW Wireless Sensor Network</p>

        <p id="updated">Waiting for first transmission...</p>

    </div>

</div>


<script>

async function updateDashboard() {

    try {

        const response = await fetch("/data", {
            cache: "no-store"
        });

        const data = await response.json();


        // CONNECTION STATUS

        document.getElementById("connection").innerText =
            data.connected ? "CONNECTED" : "WAITING / OFFLINE";


        // PACKETS

        document.getElementById("packets").innerText =
            data.packets;


        // SEQUENCE

        document.getElementById("sequence").innerText =
            data.sequence;


        // IR SENSOR

        const obstacleElement =
            document.getElementById("obstacle");

        if (data.connected) {

            if (data.obstacle) {

                obstacleElement.innerText =
                    "OBSTACLE DETECTED!";

                obstacleElement.className =
                    "obstacle-status detected";

            } else {

                obstacleElement.innerText =
                    "NO OBSTACLE";

                obstacleElement.className =
                    "obstacle-status clear";
            }

        } else {

            obstacleElement.innerText =
                "NO DATA";

            obstacleElement.className =
                "obstacle-status";
        }


        // BMP280 TEMPERATURE

        document.getElementById("temperature").innerText =
            data.bmpValid ? data.temperature.toFixed(2) : "--";


        // PRESSURE

        document.getElementById("pressure").innerText =
            data.bmpValid ? data.pressure.toFixed(2) : "--";


        // ALTITUDE

        document.getElementById("altitude").innerText =
            data.bmpValid ? data.altitude.toFixed(2) : "--";


        // UPDATE TIME

        if (data.connected) {

            document.getElementById("updated").innerText =
                "Last packet received " + data.lastPacketAge + " seconds ago";

        } else {

            document.getElementById("updated").innerText =
                "Waiting for transmitter...";
        }

    }

    catch(error) {

        document.getElementById("connection").innerText =
            "SERVER ERROR";

        console.log(error);

    }

}


// Refresh dashboard every second.

setInterval(updateDashboard, 1000);

updateDashboard();

</script>

</body>

</html>

)rawliteral";


// =====================================================
// 6. ROOT PAGE
// =====================================================

void handleRoot() {

    server.send_P(
        200,
        "text/html",
        MAIN_page
    );
}


// =====================================================
// 7. SENSOR DATA JSON API
// =====================================================

void handleData() {

    SensorPacket snapshot;

    uint32_t packetCount;
    uint32_t packetTime;
    bool hasReceivedData;

    portENTER_CRITICAL(&dataMux);

    memcpy(
        &snapshot,
        &receivedData,
        sizeof(SensorPacket)
    );

    packetCount = receivedPackets;

    packetTime = lastPacketTime;

    hasReceivedData = dataReceived;

    portEXIT_CRITICAL(&dataMux);


    uint32_t now = millis();

    uint32_t age = hasReceivedData
        ? now - packetTime
        : 0;

    // Consider connection lost if no packet
    // has arrived for more than 5 seconds.

    bool connected =
        hasReceivedData && age < 5000;


    String json = "{";

    json += "\"connected\":";
    json += connected ? "true" : "false";

    json += ",\"packets\":";
    json += String(packetCount);

    json += ",\"sequence\":";
    json += String(snapshot.sequence);

    json += ",\"obstacle\":";
    json += snapshot.obstacle ? "true" : "false";

    json += ",\"bmpValid\":";
    json += snapshot.bmpValid ? "true" : "false";

    json += ",\"temperature\":";
    json += String(snapshot.bmpTemperature, 2);

    json += ",\"pressure\":";
    json += String(snapshot.pressure, 2);

    json += ",\"altitude\":";
    json += String(snapshot.altitude, 2);

    json += ",\"lastPacketAge\":";
    json += String(age / 1000.0f, 1);

    json += "}";


    server.send(
        200,
        "application/json",
        json
    );
}


// =====================================================
// 8. INITIALIZE WEB SERVER
// =====================================================

void initializeWebServer() {

    server.on("/", HTTP_GET, handleRoot);

    server.on("/data", HTTP_GET, handleData);

    server.begin();

    Serial.println("Web server started!");
}


// =====================================================
// 9. SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();

    Serial.println("======================================");

    Serial.println(" ESP32 WIRELESS SENSOR RECEIVER");

    Serial.println("======================================");


    // -------------------------------------------------
    // Start Wi-Fi Access Point
    // -------------------------------------------------

    WiFi.mode(WIFI_AP);

    bool apStarted = WiFi.softAP(
        AP_SSID,
        AP_PASSWORD,
        WIFI_CHANNEL,
        0,
        4
    );

    if (!apStarted) {

        Serial.println("Failed to start Wi-Fi Access Point!");

        while (true) {
            delay(1000);
        }
    }


    Serial.println("\nWi-Fi Access Point Started!");

    Serial.print("Wi-Fi Name: ");
    Serial.println(AP_SSID);

    Serial.print("Password: ");
    Serial.println(AP_PASSWORD);

    Serial.print("Dashboard IP: ");
    Serial.println(WiFi.softAPIP());

    Serial.print("Receiver AP MAC: ");
    Serial.println(WiFi.softAPmacAddress());

    Serial.print("Wi-Fi Channel: ");
    Serial.println(WIFI_CHANNEL);


    // -------------------------------------------------
    // Initialize ESP-NOW
    // -------------------------------------------------

    if (esp_now_init() != ESP_OK) {

        Serial.println("ESP-NOW initialization failed!");

        while (true) {
            delay(1000);
        }
    }


    // Register receive callback.

    esp_now_register_recv_cb(onDataReceived);

    Serial.println("\nESP-NOW initialized successfully!");

    Serial.println("Waiting for transmitter data...");


    // -------------------------------------------------
    // Initialize Web Server
    // -------------------------------------------------

    initializeWebServer();


    Serial.println("\n======================================");

    Serial.println("RECEIVER READY!");

    Serial.println("Connect your phone or laptop to:");

    Serial.println("ESP32_SENSOR_MONITOR");

    Serial.println("Open http://192.168.4.1");

    Serial.println("======================================");
}


// =====================================================
// 10. MAIN LOOP
// =====================================================

void loop() {

    server.handleClient();

    delay(2);
}