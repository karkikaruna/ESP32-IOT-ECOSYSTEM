#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_BMP280.h>
#include <math.h>
#include "webpage.h"  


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


const char* AP_SSID = "week3dash";
const char* AP_PASSWORD = "12345678";
on.

const char* WIFI_SSID = "";
const char* WIFI_PASSWORD = "";



#define DHT_PIN 4
#define IR_PIN 27
#define GAS_PIN 34
#define SOIL_PIN 35  

#define DHT_TYPE DHT11

#define SOIL_DRY_RAW 4095
#define SOIL_WET_RAW 2752

#define BMP_SDA 21
#define BMP_SCL 22



#define IR_ACTIVE_LOW true



const unsigned long SENSOR_INTERVAL = 2000;


const unsigned long SAVE_INTERVAL = 30000;


DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_BMP280 bmp;
WebServer server(80);
Preferences preferences;


struct SensorData {

    float temperature = 0;
    float humidity = 0;

    bool irDetected = false;

    int gasRaw = 0;

    float pressure = 0;
    float altitude = 0;

    int soilRaw = 0;
    int soilPercent = 0;

    // Whether historical data exists.
    bool dhtValid = false;
    bool irValid = false;
    bool gasValid = false;
    bool bmpValid = false;
    bool soilValid = false;

    // Whether the sensor is currently giving successful readings.
    bool dhtLive = false;
    bool irLive = false;
    bool gasLive = false;
    bool bmpLive = false;
    bool soilLive = false;
};

SensorData data;


bool bmpAvailable = false;

unsigned long lastSensorRead = 0;
unsigned long lastDataSave = 0;

bool hasUnsavedData = false;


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


void loadData() {

    preferences.begin("sensor-data", true);

    data.dhtValid    = preferences.getBool("dhtValid", false);
    data.temperature = preferences.getFloat("temp", 0);
    data.humidity    = preferences.getFloat("humidity", 0);

    data.irValid     = preferences.getBool("irValid", false);
    data.irDetected  = preferences.getBool("irDetected", false);

    data.gasValid    = preferences.getBool("gasValid", false);
    data.gasRaw      = preferences.getInt("gasRaw", 0);

    data.bmpValid    = preferences.getBool("bmpValid", false);
    data.pressure    = preferences.getFloat("pressure", 0);
    data.altitude    = preferences.getFloat("altitude", 0);

    data.soilValid   = preferences.getBool("soilValid", false);
    data.soilRaw     = preferences.getInt("soilRaw", 0);
    data.soilPercent = preferences.getInt("soilPct", 0);

    preferences.end();

    // All sensors start as not live until they read successfully.
    data.dhtLive = false;
    data.irLive = false;
    data.gasLive = false;
    data.bmpLive = false;
    data.soilLive = false;

    Serial.println("\n================================");
    Serial.println("PREVIOUS DATA RESTORED");
    Serial.println("================================");

    if (data.dhtValid) {
        Serial.printf("Temperature: %.1f C\n", data.temperature);
        Serial.printf("Humidity: %.1f %%\n", data.humidity);
    } else {
        Serial.println("DHT11: No previous data");
    }

    if (data.irValid) {
        Serial.printf("IR: %s\n", data.irDetected ? "Detected" : "Not detected");
    } else {
        Serial.println("IR: No previous data");
    }

    if (data.gasValid) {
        Serial.printf("Gas raw value: %d\n", data.gasRaw);
    } else {
        Serial.println("Gas: No previous data");
    }

    if (data.bmpValid) {
        Serial.printf("Pressure: %.2f hPa\n", data.pressure);
        Serial.printf("Altitude: %.2f m\n", data.altitude);
    } else {
        Serial.println("BMP280: No previous data");
    }

    if (data.soilValid) {
        Serial.printf("Soil raw: %d | Moisture: %d%%\n", data.soilRaw, data.soilPercent);
    } else {
        Serial.println("Soil moisture: No previous data");
    }

    Serial.println("================================\n");
}


void initializeSensors() {

    Serial.println("\nInitializing selected sensors...");

    #if TEST_MODE == DHT_TEST || TEST_MODE == ALL_TEST
        dht.begin();
        Serial.println("[DHT11] Initialized");
    #endif

    #if TEST_MODE == IR_TEST || TEST_MODE == ALL_TEST
        pinMode(IR_PIN, INPUT);
        Serial.println("[IR] Initialized");
    #endif

    #if TEST_MODE == GAS_TEST || TEST_MODE == ALL_TEST
        pinMode(GAS_PIN, INPUT);
        analogReadResolution(12);
        Serial.println("[GAS] Initialized");
    #endif

    #if TEST_MODE == SOIL_TEST || TEST_MODE == ALL_TEST
        pinMode(SOIL_PIN, INPUT);
        analogReadResolution(12);
        analogSetPinAttenuation(SOIL_PIN, ADC_11db);
        Serial.println("[SOIL] Initialized on GPIO35 (AO), 12-bit ADC");
        Serial.printf("[SOIL] Calibration: dry=%d, wet=%d\n", SOIL_DRY_RAW, SOIL_WET_RAW);
    #endif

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


void readDHT() {

    float temp = dht.readTemperature();
    float hum = dht.readHumidity();

    if (!isnan(temp) && !isnan(hum)) {

        data.temperature = temp;
        data.humidity = hum;
        data.dhtValid = true;
        data.dhtLive = true;
        hasUnsavedData = true;

        Serial.printf("[DHT11] Temperature: %.1f C | Humidity: %.1f %%\n", temp, hum);

    } else {

        data.dhtLive = false;
        Serial.println("[DHT11] Reading failed. Previous data retained.");
    }
}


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

    Serial.printf("[IR] Object: %s\n", data.irDetected ? "Detected" : "Not detected");
}


void readGas() {

    int value = analogRead(GAS_PIN);

    data.gasRaw = value;
    data.gasValid = true;
    data.gasLive = true;
    hasUnsavedData = true;

    Serial.printf("[GAS] Raw ADC Value: %d / 4095\n", value);
}


void readSoil() {

    // Average several readings to reduce ADC noise.
    const int samples = 20;
    uint32_t total = 0;

    // Discard the first conversion.
    analogRead(SOIL_PIN);
    delay(5);

    for (int i = 0; i < samples; i++) {
        total += analogRead(SOIL_PIN);
        delay(5);
    }

    int raw = (int)(total / samples);

    // Dry is the higher ADC endpoint for this sensor.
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

    Serial.printf("[SOIL] Raw ADC: %d / 4095 | Moisture: %d%% | %s\n", raw, percent, condition);
}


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

        Serial.printf("[BMP280] Pressure: %.2f hPa | Altitude: %.2f m\n", pressure, altitude);

    } else {

        data.bmpLive = false;
        Serial.println("[BMP280] Reading failed.");
    }
}


void readSensors() {

    Serial.println("\n---------- SENSOR READINGS ----------");

    bool hadDHT  = data.dhtValid;
    bool hadIR   = data.irValid;
    bool hadGas  = data.gasValid;
    bool hadBMP  = data.bmpValid;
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
        (!hadDHT  && data.dhtValid)  ||
        (!hadIR   && data.irValid)   ||
        (!hadGas  && data.gasValid)  ||
        (!hadBMP  && data.bmpValid)  ||
        (!hadSoil && data.soilValid);

    if (firstReading) {
        saveData();
    }
}


void handleStorage() {

    if (!hasUnsavedData) {
        return;
    }

    if (millis() - lastDataSave >= SAVE_INTERVAL) {
        saveData();
    }
}


String getSensorJSON() {

    String json = "{";

    json += "\"mode\":\"" + getTestMode() + "\",";

    // DHT11
    json += "\"temperature\":";
    json += data.dhtValid ? String(data.temperature, 1) : String("null");
    json += ",\"humidity\":";
    json += data.dhtValid ? String(data.humidity, 1) : String("null");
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
    json += data.gasValid ? String(data.gasRaw) : String("null");
    json += ",\"gasValid\":";
    json += data.gasValid ? "true" : "false";
    json += ",\"gasLive\":";
    json += data.gasLive ? "true" : "false";

    // BMP280
    json += ",\"pressure\":";
    json += data.bmpValid ? String(data.pressure, 2) : String("null");
    json += ",\"altitude\":";
    json += data.bmpValid ? String(data.altitude, 2) : String("null");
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


void handleRoot() {

    server.send_P(200, "text/html", webpage);
}

void handleData() {

    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", getSensorJSON());
}


void initializeWiFi() {

    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(false);

    
    bool apStarted = WiFi.softAP(AP_SSID, AP_PASSWORD);

    if (apStarted) {
        Serial.println("\n[WIFI] Access Point Started");
        Serial.print("SSID: ");
        Serial.println(AP_SSID);
        Serial.print("Password: ");
        Serial.println(AP_PASSWORD);
        Serial.print("Dashboard IP: ");
        Serial.println(WiFi.softAPIP());
    }

   
    if (strlen(WIFI_SSID) > 0) {

        Serial.println("\nConnecting to existing Wi-Fi...");
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

        unsigned long start = millis();

        while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
            delay(500);
            Serial.print(".");
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.println("\n[WIFI] Router Connected");
            Serial.print("Router IP: ");
            Serial.println(WiFi.localIP());
        } else {
            Serial.println("\n[WIFI] Router unavailable.");
            Serial.println("[WIFI] Offline AP remains active.");
        }
    }
}


void setup() {

    Serial.begin(115200);
    delay(1000);

    Serial.println("\n================================");
    Serial.println("ESP32 SENSOR MONITORING SYSTEM");
    Serial.println("================================");
    Serial.print("Testing Mode: ");
    Serial.println(getTestMode());

    loadData();            // Restore previous sensor readings.
    initializeSensors();   // Initialize selected sensor(s).
    initializeWiFi();      // Start access point (and router if set).

    server.on("/", handleRoot);
    server.on("/data", handleData);
    server.begin();

    Serial.println("\n[SERVER] Web Server Started");
    Serial.println("Dashboard: http://192.168.4.1");
    Serial.println("================================");
}


void loop() {

    server.handleClient();

    if (millis() - lastSensorRead >= SENSOR_INTERVAL) {
        lastSensorRead = millis();
        readSensors();
    }

    handleStorage();
}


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