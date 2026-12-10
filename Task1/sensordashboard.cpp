#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_BMP280.h>
#include <math.h>

// =====================================================
// 1. TEST MODE CONFIGURATION
// =====================================================

// Select ONE sensor at a time.
// Change this value whenever you switch sensors.

#define DHT_TEST  1
#define IR_TEST   2
#define GAS_TEST  3
#define BMP_TEST  4
#define SOIL_TEST 5
#define ALL_TEST  6

#define TEST_MODE GAS_TEST

/*
    TEST_MODE options:

    DHT_TEST  -> Test only DHT11
    IR_TEST   -> Test only IR sensor
    GAS_TEST  -> Test only Gas sensor
    BMP_TEST  -> Test only BMP280
    SOIL_TEST -> Test only soil moisture sensor
    ALL_TEST  -> Test all sensors together
*/

// =====================================================
// 2. WIFI CONFIGURATION
// =====================================================

// ESP32 local Wi-Fi network.
// Works without internet.

const char* AP_SSID = "week3dash";
const char* AP_PASSWORD = "12345678";

// Optional existing Wi-Fi.
// Leave empty for offline operation.

const char* WIFI_SSID = "";
const char* WIFI_PASSWORD = "";

// =====================================================
// 3. GPIO CONFIGURATION
// =====================================================

#define DHT_PIN 4
#define IR_PIN 27
#define GAS_PIN 34
#define SOIL_PIN 35  // Soil sensor AO pin (ADC1)

#define DHT_TYPE DHT11

// Initial calibration based on the readings you reported:
// dry/air readings were around 4000 and the lowest reading
// observed with the probe in water was around 3684.
// These are STARTING values, not universal sensor values.
// Recalibrate using dry soil and damp soil for meaningful results.

#define SOIL_DRY_RAW 4095
#define SOIL_WET_RAW 2752

#define BMP_SDA 21
#define BMP_SCL 22

// Most IR obstacle detection modules are active LOW.

#define IR_ACTIVE_LOW true

// =====================================================
// 4. SENSOR TIMING
// =====================================================

const unsigned long SENSOR_INTERVAL = 2000;

// Save flash data periodically rather than writing
// to flash every two seconds.

const unsigned long SAVE_INTERVAL = 30000;

// =====================================================
// 5. OBJECT INITIALIZATION
// =====================================================

DHT dht(DHT_PIN, DHT_TYPE);

Adafruit_BMP280 bmp;

WebServer server(80);

Preferences preferences;

// =====================================================
// 6. SENSOR DATA
// =====================================================

struct SensorData {

    float temperature = 0;
    float humidity = 0;

    bool irDetected = false;

    int gasRaw = 0;

    float pressure = 0;
    float altitude = 0;

    int soilRaw = 0;
    int soilPercent = 0;

    // Indicates whether historical data exists.

    bool dhtValid = false;
    bool irValid = false;
    bool gasValid = false;
    bool bmpValid = false;
    bool soilValid = false;

    // Indicates whether the sensor is currently
    // providing successful readings.

    bool dhtLive = false;
    bool irLive = false;
    bool gasLive = false;
    bool bmpLive = false;
    bool soilLive = false;
};

SensorData data;

// =====================================================
// 7. GLOBAL VARIABLES
// =====================================================

bool bmpAvailable = false;

unsigned long lastSensorRead = 0;
unsigned long lastDataSave = 0;

bool hasUnsavedData = false;

// =====================================================
// 8. GET TEST MODE NAME
// =====================================================

String getTestMode() {

    #if TEST_MODE == DHT_TEST

        return "DHT11 TEST";

    #elif TEST_MODE == IR_TEST

        return "IR SENSOR TEST";

    #elif TEST_MODE == GAS_TEST

        return "GAS SENSOR TEST";

    #elif TEST_MODE == BMP_TEST

        return "BMP280 TEST";

    #elif TEST_MODE == SOIL_TEST

        return "SOIL MOISTURE TEST";

    #elif TEST_MODE == ALL_TEST

        return "ALL SENSORS TEST";

    #else

        return "UNKNOWN";

    #endif
}

// =====================================================
// 9. SAVE DATA TO ESP32 FLASH
// =====================================================

void saveData() {

    preferences.begin("sensor-data", false);

    // DHT11

    preferences.putBool("dhtValid", data.dhtValid);

    preferences.putFloat("temp", data.temperature);

    preferences.putFloat("humidity", data.humidity);

    // IR

    preferences.putBool("irValid", data.irValid);

    preferences.putBool("irDetected", data.irDetected);

    // GAS

    preferences.putBool("gasValid", data.gasValid);

    preferences.putInt("gasRaw", data.gasRaw);

    // BMP280

    preferences.putBool("bmpValid", data.bmpValid);

    preferences.putFloat("pressure", data.pressure);

    preferences.putFloat("altitude", data.altitude);

    // SOIL MOISTURE

    preferences.putBool("soilValid", data.soilValid);

    preferences.putInt("soilRaw", data.soilRaw);

    preferences.putInt("soilPct", data.soilPercent);

    preferences.end();

    hasUnsavedData = false;

    lastDataSave = millis();

    Serial.println("\n[FLASH] Sensor data saved successfully.");
}

// =====================================================
// 10. LOAD PREVIOUS DATA
// =====================================================

void loadData() {

    preferences.begin("sensor-data", true);

    data.dhtValid = preferences.getBool("dhtValid", false);

    data.temperature = preferences.getFloat("temp", 0);

    data.humidity = preferences.getFloat("humidity", 0);

    data.irValid = preferences.getBool("irValid", false);

    data.irDetected = preferences.getBool("irDetected", false);

    data.gasValid = preferences.getBool("gasValid", false);

    data.gasRaw = preferences.getInt("gasRaw", 0);

    data.bmpValid = preferences.getBool("bmpValid", false);

    data.pressure = preferences.getFloat("pressure", 0);

    data.altitude = preferences.getFloat("altitude", 0);

    data.soilValid = preferences.getBool("soilValid", false);

    data.soilRaw = preferences.getInt("soilRaw", 0);

    data.soilPercent = preferences.getInt("soilPct", 0);

    preferences.end();

    // All sensors start as not currently live.
    // They become live after successful readings.

    data.dhtLive = false;
    data.irLive = false;
    data.gasLive = false;
    data.bmpLive = false;
    data.soilLive = false;

    Serial.println("\n================================");
    Serial.println("PREVIOUS DATA RESTORED");
    Serial.println("================================");

    if (data.dhtValid) {

        Serial.printf(
            "Temperature: %.1f C\n",
            data.temperature
        );

        Serial.printf(
            "Humidity: %.1f %%\n",
            data.humidity
        );

    } else {

        Serial.println("DHT11: No previous data");

    }

    if (data.irValid) {

        Serial.printf(
            "IR: %s\n",
            data.irDetected ? "Detected" : "Not detected"
        );

    } else {

        Serial.println("IR: No previous data");

    }

    if (data.gasValid) {

        Serial.printf(
            "Gas raw value: %d\n",
            data.gasRaw
        );

    } else {

        Serial.println("Gas: No previous data");

    }

    if (data.bmpValid) {

        Serial.printf(
            "Pressure: %.2f hPa\n",
            data.pressure
        );

        Serial.printf(
            "Altitude: %.2f m\n",
            data.altitude
        );

    } else {

        Serial.println("BMP280: No previous data");

    }

    if (data.soilValid) {

        Serial.printf(
            "Soil raw: %d | Moisture: %d%%\n",
            data.soilRaw,
            data.soilPercent
        );

    } else {

        Serial.println("Soil moisture: No previous data");

    }

    Serial.println("================================\n");
}

// =====================================================
// 11. INITIALIZE SELECTED SENSORS
// =====================================================

void initializeSensors() {

    Serial.println("\nInitializing selected sensors...");

    // DHT11

    #if TEST_MODE == DHT_TEST || TEST_MODE == ALL_TEST

        dht.begin();

        Serial.println("[DHT11] Initialized");

    #endif

    // IR SENSOR

    #if TEST_MODE == IR_TEST || TEST_MODE == ALL_TEST

        pinMode(IR_PIN, INPUT);

        Serial.println("[IR] Initialized");

    #endif

    // GAS SENSOR

    #if TEST_MODE == GAS_TEST || TEST_MODE == ALL_TEST

        pinMode(GAS_PIN, INPUT);

        analogReadResolution(12);

        Serial.println("[GAS] Initialized");

    #endif

    // SOIL MOISTURE SENSOR

    #if TEST_MODE == SOIL_TEST || TEST_MODE == ALL_TEST

        pinMode(SOIL_PIN, INPUT);

        analogReadResolution(12);

        analogSetPinAttenuation(SOIL_PIN, ADC_11db);

        Serial.println("[SOIL] Initialized on GPIO35 (AO), 12-bit ADC");

        Serial.printf(
            "[SOIL] Calibration: dry=%d, wet=%d\n",
            SOIL_DRY_RAW,
            SOIL_WET_RAW
        );

    #endif

    // BMP280

    #if TEST_MODE == BMP_TEST || TEST_MODE == ALL_TEST

        Wire.begin(BMP_SDA, BMP_SCL);

        bmpAvailable = bmp.begin(0x76);

        if (!bmpAvailable) {

            bmpAvailable = bmp.begin(0x77);

        }

        if (bmpAvailable) {

            bmp.setSampling(
                Adafruit_BMP280::MODE_NORMAL,
                Adafruit_BMP280::SAMPLING_X2,
                Adafruit_BMP280::SAMPLING_X16,
                Adafruit_BMP280::FILTER_X16,
                Adafruit_BMP280::STANDBY_MS_500
            );

            Serial.println("[BMP280] Initialized");

        } else {

            Serial.println("[BMP280] Not detected");

        }

    #endif
}

// =====================================================
// 12. READ DHT11
// =====================================================

void readDHT() {

    float temp = dht.readTemperature();

    float hum = dht.readHumidity();

    if (!isnan(temp) && !isnan(hum)) {

        data.temperature = temp;

        data.humidity = hum;

        data.dhtValid = true;

        data.dhtLive = true;

        hasUnsavedData = true;

        Serial.printf(
            "[DHT11] Temperature: %.1f C | Humidity: %.1f %%\n",
            temp,
            hum
        );

    } else {

        data.dhtLive = false;

        Serial.println(
            "[DHT11] Reading failed. Previous data retained."
        );

    }
}

// =====================================================
// 13. READ IR SENSOR
// =====================================================

void readIR() {

    int value = digitalRead(IR_PIN);

    #if IR_ACTIVE_LOW

        data.irDetected = (value == LOW);

    #else

        data.irDetected = (value == HIGH);

    #endif

    data.irValid = true;

    data.irLive = true;

    hasUnsavedData = true;

    Serial.printf(
        "[IR] Object: %s\n",
        data.irDetected ? "Detected" : "Not detected"
    );
}

// =====================================================
// 14. READ GAS SENSOR
// =====================================================

void readGas() {

    int value = analogRead(GAS_PIN);

    data.gasRaw = value;

    data.gasValid = true;

    data.gasLive = true;

    hasUnsavedData = true;

    Serial.printf(
        "[GAS] Raw ADC Value: %d / 4095\n",
        value
    );
}

// =====================================================
// 15. READ SOIL MOISTURE SENSOR
// =====================================================

void readSoil() {

    // Take multiple readings to reduce ADC noise.

    const int samples = 20;

    uint32_t total = 0;

    // Discard the first conversion after startup/settling.

    analogRead(SOIL_PIN);

    delay(5);

    for (int i = 0; i < samples; i++) {

        total += analogRead(SOIL_PIN);

        delay(5);

    }

    int raw = (int)(total / samples);

    // This sensor's readings decreased when the prongs were
    // immersed, so dry is the higher ADC endpoint.
    // The calculation also works if you later reverse the
    // calibration endpoints, provided they are not equal.

    int percent = 0;

    if (SOIL_DRY_RAW != SOIL_WET_RAW) {

        float moisture =
            ((float)SOIL_DRY_RAW - (float)raw) * 100.0f /
            ((float)SOIL_DRY_RAW - (float)SOIL_WET_RAW);

        percent = (int)lroundf(moisture);

        percent = constrain(percent, 0, 100);

    }

    data.soilRaw = raw;

    data.soilPercent = percent;

    data.soilValid = true;

    data.soilLive = true;

    hasUnsavedData = true;

    const char* condition =
        (percent < 30) ? "DRY" :
        (percent < 70) ? "MODERATE" : "WET";

    Serial.printf(
        "[SOIL] Raw ADC: %d / 4095 | Moisture: %d%% | %s\n",
        raw,
        percent,
        condition
    );
}

// =====================================================
// 16. READ BMP280
// =====================================================

void readBMP() {

    if (!bmpAvailable) {

        data.bmpLive = false;

        Serial.println("[BMP280] Sensor unavailable.");

        return;

    }

    float pressure = bmp.readPressure() / 100.0F;

    float altitude = bmp.readAltitude(1013.25F);

    if (isfinite(pressure) && isfinite(altitude)) {

        data.pressure = pressure;

        data.altitude = altitude;

        data.bmpValid = true;

        data.bmpLive = true;

        hasUnsavedData = true;

        Serial.printf(
            "[BMP280] Pressure: %.2f hPa | Altitude: %.2f m\n",
            pressure,
            altitude
        );

    } else {

        data.bmpLive = false;

        Serial.println("[BMP280] Reading failed.");

    }
}

// =====================================================
// 17. READ SELECTED SENSOR
// =====================================================

void readSensors() {

    Serial.println("\n---------- SENSOR READINGS ----------");

    bool hadDHT = data.dhtValid;

    bool hadIR = data.irValid;

    bool hadGas = data.gasValid;

    bool hadBMP = data.bmpValid;

    bool hadSoil = data.soilValid;

    #if TEST_MODE == DHT_TEST

        readDHT();

    #elif TEST_MODE == IR_TEST

        readIR();

    #elif TEST_MODE == GAS_TEST

        readGas();

    #elif TEST_MODE == BMP_TEST

        readBMP();

    #elif TEST_MODE == SOIL_TEST

        readSoil();

    #elif TEST_MODE == ALL_TEST

        readDHT();

        readIR();

        readGas();

        readBMP();

        readSoil();

    #endif

    Serial.println("-------------------------------------");

    // Save immediately when a sensor gets its first valid reading.

    bool firstReading =
        (!hadDHT && data.dhtValid) ||
        (!hadIR && data.irValid) ||
        (!hadGas && data.gasValid) ||
        (!hadBMP && data.bmpValid) ||
        (!hadSoil && data.soilValid);

    if (firstReading) {

        saveData();

    }
}

// =====================================================
// 18. PERIODIC FLASH SAVE
// =====================================================

void handleStorage() {

    if (!hasUnsavedData) {

        return;

    }

    if (millis() - lastDataSave >= SAVE_INTERVAL) {

        saveData();

    }

}

// =====================================================
// 19. GENERATE JSON DATA
// =====================================================

String getSensorJSON() {

    String json = "{";

    json += "\"mode\":\"" + getTestMode() + "\",";

    // DHT11

    json += "\"temperature\":";

    json += data.dhtValid
            ? String(data.temperature, 1)
            : String("null");

    json += ",\"humidity\":";

    json += data.dhtValid
            ? String(data.humidity, 1)
            : String("null");

    json += ",\"dhtValid\":";

    json += data.dhtValid ? "true" : "false";

    json += ",\"dhtLive\":";

    json += data.dhtLive ? "true" : "false";

    // IR

    json += ",\"irDetected\":";

    if (data.irValid) {

        json += data.irDetected ? "true" : "false";

    } else {

        json += "null";

    }

    json += ",\"irValid\":";

    json += data.irValid ? "true" : "false";

    json += ",\"irLive\":";

    json += data.irLive ? "true" : "false";

    // GAS

    json += ",\"gasRaw\":";

    json += data.gasValid
            ? String(data.gasRaw)
            : String("null");

    json += ",\"gasValid\":";

    json += data.gasValid ? "true" : "false";

    json += ",\"gasLive\":";

    json += data.gasLive ? "true" : "false";

    // BMP280

    json += ",\"pressure\":";

    json += data.bmpValid
            ? String(data.pressure, 2)
            : String("null");

    json += ",\"altitude\":";

    json += data.bmpValid
            ? String(data.altitude, 2)
            : String("null");

    json += ",\"bmpValid\":";

    json += data.bmpValid ? "true" : "false";

    json += ",\"bmpLive\":";

    json += data.bmpLive ? "true" : "false";

    // SOIL MOISTURE

    json += ",\"soilRaw\":";

    json += data.soilValid ? String(data.soilRaw) : String("null");

    json += ",\"soilPercent\":";

    json += data.soilValid ? String(data.soilPercent) : String("null");

    json += ",\"soilValid\":";

    json += data.soilValid ? "true" : "false";

    json += ",\"soilLive\":";

    json += data.soilLive ? "true" : "false";

    json += "}";

    return json;
}

// =====================================================
// 20. WEB DASHBOARD HTML
// =====================================================

const char webpage[] PROGMEM = R"rawliteral(

<!DOCTYPE html>

<html>

<head>

<meta charset="UTF-8">

<meta name="viewport" content="width=device-width, initial-scale=1">

<title>ESP32 Sensor Dashboard</title>

<style>

* {
    box-sizing: border-box;
}

body {
    margin: 0;
    font-family: Arial, sans-serif;
    background: #101827;
    color: white;
}

header {
    background: #172438;
    padding: 25px;
    text-align: center;
    border-bottom: 1px solid #30415a;
}

header h1 {
    margin: 0;
    font-size: 25px;
}

header p {
    color: #9caec4;
}

.container {
    max-width: 1100px;
    margin: auto;
    padding: 25px;
}

.info {
    background: #1b2b41;
    border-radius: 12px;
    padding: 18px;
    margin-bottom: 22px;
    line-height: 1.8;
}

.grid {
    display: grid;
    grid-template-columns: repeat(
        auto-fit,
        minmax(220px, 1fr)
    );

    gap: 20px;
}

.card {
    background: #1b2b41;
    padding: 23px;
    border-radius: 14px;
    border: 1px solid #30415a;
}

.card h3 {
    color: #a8b8cc;
    margin-top: 0;
}

.value {
    font-size: 30px;
    font-weight: bold;
    margin: 20px 0;
    overflow-wrap: anywhere;
}

.unit {
    font-size: 15px;
    color: #a8b8cc;
}

.status {
    display: inline-block;
    padding: 6px 12px;
    border-radius: 20px;
    font-size: 12px;
    font-weight: bold;
}

.live {
    color: #4ade80;
    background: #123b2a;
}

.stored {
    color: #facc15;
    background: #443717;
}

.not-tested {
    color: #9ca3af;
    background: #303947;
}

.footer {
    text-align: center;
    margin-top: 35px;
    color: #9caec4;
}

button {
    background: #2563eb;
    border: none;
    padding: 12px 22px;
    border-radius: 8px;
    color: white;
    cursor: pointer;
    margin-top: 15px;
}

button:hover {
    background: #1d4ed8;
}

</style>

</head>

<body>

<header>

<h1>ESP32 Sensor Monitoring Dashboard</h1>

<p>Real-Time IoT Monitoring System</p>

</header>

<div class="container">

<div class="info">

<div>
    Connection:
    <strong style="color:#4ade80">
        ESP32 Connected
    </strong>
</div>

<div>
    Testing Mode:
    <strong id="mode">Loading...</strong>
</div>

<div>
    Storage:
    <strong style="color:#4ade80">
        ESP32 Flash Persistence Enabled
    </strong>
</div>

<div>
    Last Dashboard Update:
    <strong id="lastUpdate">Waiting...</strong>
</div>

</div>

<div class="grid">

<!-- DHT11 TEMPERATURE -->

<div class="card">

<h3>Temperature</h3>

<div class="value" id="temperature">
-- <span class="unit">°C</span>
</div>

<span class="status not-tested" id="dhtStatus">
NOT TESTED
</span>

</div>

<!-- DHT11 HUMIDITY -->

<div class="card">

<h3>Humidity</h3>

<div class="value" id="humidity">
-- <span class="unit">%</span>
</div>

<span class="status not-tested" id="humidityStatus">
NOT TESTED
</span>

</div>

<!-- IR -->

<div class="card">

<h3>IR Object Detection</h3>

<div class="value" id="ir">
--
</div>

<span class="status not-tested" id="irStatus">
NOT TESTED
</span>

</div>

<!-- GAS -->

<div class="card">

<h3>Gas Sensor</h3>

<div class="value" id="gas">
--
</div>

<span class="status not-tested" id="gasStatus">
NOT TESTED
</span>

<p style="color:#9caec4;font-size:12px">
Raw ADC value (0-4095)
</p>

</div>

<!-- PRESSURE -->

<div class="card">

<h3>Atmospheric Pressure</h3>

<div class="value" id="pressure">
-- <span class="unit">hPa</span>
</div>

<span class="status not-tested" id="bmpStatus">
NOT TESTED
</span>

</div>

<!-- ALTITUDE -->

<div class="card">

<h3>Estimated Altitude</h3>

<div class="value" id="altitude">
-- <span class="unit">m</span>
</div>

<span class="status not-tested" id="altitudeStatus">
NOT TESTED
</span>

</div>

<!-- SOIL MOISTURE -->

<div class="card">

<h3>Soil Moisture</h3>

<div class="value" id="soilPercent">
-- <span class="unit">%</span>
</div>

<span class="status not-tested" id="soilStatus">
NOT TESTED
</span>

<p style="color:#9caec4;font-size:12px">
Raw ADC: <span id="soilRaw">--</span> / 4095
</p>

<p style="color:#9caec4;font-size:12px">
Estimated condition: <span id="soilCondition">--</span>
</p>

<p style="color:#9caec4;font-size:11px">
Percentage is an approximate, sensor-calibrated estimate.
</p>

</div>

</div>

<div class="footer">

<p>ESP32 DevKit V1</p>

<p>Dashboard refresh interval: 2 seconds</p>

<button onclick="updateData()">
Refresh Dashboard
</button>

</div>

</div>

<script>

// =================================================
// UPDATE SENSOR VALUES
// =================================================

function showValue(id, value, unit = "") {

    const element = document.getElementById(id);

    if (value === null) {

        element.innerHTML = "--";

    } else {

        element.innerHTML =
            value + ' <span class="unit">' +
            unit + '</span>';

    }

}

// =================================================
// UPDATE SENSOR STATUS
// =================================================

function setStatus(id, valid, live) {

    const element = document.getElementById(id);

    element.className = "status";

    if (live) {

        element.classList.add("live");

        element.innerText = "LIVE";

    }

    else if (valid) {

        element.classList.add("stored");

        element.innerText = "STORED";

    }

    else {

        element.classList.add("not-tested");

        element.innerText = "NOT TESTED";

    }

}

// =================================================
// FETCH ESP32 DATA
// =================================================

async function updateData() {

    try {

        const response = await fetch(
            "/data?t=" + Date.now(),
            { cache: "no-store" }
        );

        if (!response.ok) {

            throw new Error("Server error");

        }

        const data = await response.json();

        // MODE

        document.getElementById("mode").innerText =
            data.mode;

        // DHT11

        showValue(
            "temperature",
            data.temperature,
            "°C"
        );

        showValue(
            "humidity",
            data.humidity,
            "%"
        );

        setStatus(
            "dhtStatus",
            data.dhtValid,
            data.dhtLive
        );

        setStatus(
            "humidityStatus",
            data.dhtValid,
            data.dhtLive
        );

        // IR

        document.getElementById("ir").innerText =
            data.irDetected === null
            ? "--"
            : data.irDetected
                ? "Detected"
                : "Clear";

        setStatus(
            "irStatus",
            data.irValid,
            data.irLive
        );

        // GAS

        showValue(
            "gas",
            data.gasRaw
        );

        setStatus(
            "gasStatus",
            data.gasValid,
            data.gasLive
        );

        // BMP280

        showValue(
            "pressure",
            data.pressure,
            "hPa"
        );

        showValue(
            "altitude",
            data.altitude,
            "m"
        );

        setStatus(
            "bmpStatus",
            data.bmpValid,
            data.bmpLive
        );

        setStatus(
            "altitudeStatus",
            data.bmpValid,
            data.bmpLive
        );

        // SOIL MOISTURE

        showValue(
            "soilPercent",
            data.soilPercent,
            "%"
        );

        document.getElementById("soilRaw").innerText =
            data.soilRaw === null ? "--" : data.soilRaw;

        document.getElementById("soilCondition").innerText =
            data.soilPercent === null ? "--" :
            data.soilPercent < 30 ? "DRY" :
            data.soilPercent < 70 ? "MODERATE" : "WET";

        setStatus(
            "soilStatus",
            data.soilValid,
            data.soilLive
        );

        document.getElementById("lastUpdate").innerText =
            new Date().toLocaleTimeString();

    }

    catch(error) {

        document.getElementById("lastUpdate").innerText =
            "Connection lost";

        console.error(error);

    }

}

// Initial fetch

updateData();

// Refresh every 2 seconds

setInterval(updateData, 2000);

</script>

</body>

</html>

)rawliteral";

// =====================================================
// 21. WEB SERVER ROUTES
// =====================================================

void handleRoot() {

    server.send_P(
        200,
        "text/html",
        webpage
    );

}

void handleData() {

    server.sendHeader(
        "Cache-Control",
        "no-store"
    );

    server.send(
        200,
        "application/json",
        getSensorJSON()
    );

}

// =====================================================
// 22. WIFI INITIALIZATION
// =====================================================

void initializeWiFi() {

    WiFi.mode(WIFI_AP_STA);

    WiFi.setSleep(false);

    // Start ESP32 Access Point.

    bool apStarted = WiFi.softAP(
        AP_SSID,
        AP_PASSWORD
    );

    if (apStarted) {

        Serial.println("\n[WIFI] Access Point Started");

        Serial.print("SSID: ");
        Serial.println(AP_SSID);

        Serial.print("Password: ");
        Serial.println(AP_PASSWORD);

        Serial.print("Dashboard IP: ");
        Serial.println(WiFi.softAPIP());

    }

    // Optional router connection.

    if (strlen(WIFI_SSID) > 0) {

        Serial.println("\nConnecting to existing Wi-Fi...");

        WiFi.begin(
            WIFI_SSID,
            WIFI_PASSWORD
        );

        unsigned long start = millis();

        while (
            WiFi.status() != WL_CONNECTED &&
            millis() - start < 10000
        ) {

            delay(500);

            Serial.print(".");

        }

        if (WiFi.status() == WL_CONNECTED) {

            Serial.println("\n[WIFI] Router Connected");

            Serial.print("Router IP: ");

            Serial.println(WiFi.localIP());

        }

        else {

            Serial.println("\n[WIFI] Router unavailable.");

            Serial.println("[WIFI] Offline AP remains active.");

        }

    }

}

// =====================================================
// 23. SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println("\n================================");

    Serial.println("ESP32 SENSOR MONITORING SYSTEM");

    Serial.println("================================");

    Serial.print("Testing Mode: ");

    Serial.println(getTestMode());

    // Restore previous sensor readings.

    loadData();

    // Initialize selected sensor.

    initializeSensors();

    // Initialize Wi-Fi.

    initializeWiFi();

    // Register web routes.

    server.on("/", handleRoot);

    server.on("/data", handleData);

    // Start web server.

    server.begin();

    Serial.println("\n[SERVER] Web Server Started");

    Serial.println("Dashboard: http://192.168.4.1");

    Serial.println("================================");

}

// =====================================================
// 24. MAIN LOOP
// =====================================================

void loop() {

    // Handle dashboard requests.

    server.handleClient();

    // Read selected sensor every 2 seconds.

    if (
        millis() - lastSensorRead >= SENSOR_INTERVAL
    ) {

        lastSensorRead = millis();

        readSensors();

    }

    // Save data periodically.

    handleStorage();

}


//platformio.ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino

monitor_speed = 115200
upload_speed = 921600

lib_deps =
    adafruit/DHT sensor library
    adafruit/Adafruit BMP280 Library
    adafruit/Adafruit Unified Sensor



