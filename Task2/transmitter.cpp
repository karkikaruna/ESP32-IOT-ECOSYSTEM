#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <cstring>
#include <cstdio>
#include <cmath>

// =====================================================
// 1. RECEIVER MAC ADDRESS
// =====================================================

// Paste your receiver ESP32 MAC address here.

const char* RECEIVER_MAC_ADDRESS = "88:57:21:8E:C5:2D";

uint8_t receiverMAC[6];


// =====================================================
// 2. SENSOR CONFIGURATION
// =====================================================

// IR sensor
#define IR_PIN 27
#define IR_ACTIVE_LOW true

// BMP280 I2C pins
#define BMP_SDA 21
#define BMP_SCL 22

// BMP280 sea-level pressure for altitude estimation.
// Replace with your local sea-level pressure for better
// altitude accuracy.
#define SEA_LEVEL_HPA 1013.25


// =====================================================
// 3. ESP-NOW CONFIGURATION
// =====================================================

#define WIFI_CHANNEL 6
#define TRANSMISSION_INTERVAL 2000


// =====================================================
// 4. SENSOR OBJECTS
// =====================================================

Adafruit_BMP280 bmp;

bool bmpAvailable = false;

uint32_t sequenceNumber = 0;


// =====================================================
// 5. DATA PACKET
// =====================================================

// IMPORTANT:
// This structure must be identical in the receiver code.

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

    // New field for BMP280 altitude
    float altitude;

} SensorPacket;


SensorPacket sensorData = {};


// =====================================================
// 6. MAC ADDRESS CONVERSION
// =====================================================

bool parseMACAddress(const char* macString, uint8_t* macBytes) {

    unsigned int values[6];
    int charsRead = 0;

    int converted = sscanf(
        macString,
        "%2x:%2x:%2x:%2x:%2x:%2x%n",
        &values[0],
        &values[1],
        &values[2],
        &values[3],
        &values[4],
        &values[5],
        &charsRead
    );

    if (converted != 6 || macString[charsRead] != '\0') {
        return false;
    }

    for (int i = 0; i < 6; i++) {

        if (values[i] > 255) {
            return false;
        }

        macBytes[i] = (uint8_t)values[i];
    }

    return true;
}


// =====================================================
// 7. READ IR SENSOR
// =====================================================

void readIRSensor() {

    int irValue = digitalRead(IR_PIN);

    if (IR_ACTIVE_LOW) {

        sensorData.obstacle = (irValue == LOW);

    } else {

        sensorData.obstacle = (irValue == HIGH);
    }
}


// =====================================================
// 8. READ BMP280 SENSOR
// =====================================================

void readBMP280() {

    if (!bmpAvailable) {

        sensorData.bmpTemperature = 0;
        sensorData.pressure = 0;
        sensorData.altitude = 0;

        sensorData.bmpValid = false;

        return;
    }

    float temperature = bmp.readTemperature();

    // Convert pressure from Pa to hPa.
    float pressure = bmp.readPressure() / 100.0F;

    // Calculate estimated altitude in metres.
    float altitude = bmp.readAltitude(SEA_LEVEL_HPA);

    if (
        !isnan(temperature) &&
        !isnan(pressure) &&
        !isnan(altitude)
    ) {

        sensorData.bmpTemperature = temperature;
        sensorData.pressure = pressure;
        sensorData.altitude = altitude;

        sensorData.bmpValid = true;

    } else {

        sensorData.bmpTemperature = 0;
        sensorData.pressure = 0;
        sensorData.altitude = 0;

        sensorData.bmpValid = false;
    }
}


// =====================================================
// 9. READ ALL CONNECTED SENSORS
// =====================================================

void readSensors() {

    sensorData.sequence = ++sequenceNumber;

    // Read IR sensor
    readIRSensor();

    // Read BMP280
    readBMP280();


    // Other sensors are not connected.

    sensorData.humidity = 0;
    sensorData.dhtTemperature = 0;

    sensorData.gasRaw = 0;
    sensorData.soilRaw = 0;

    sensorData.soilPercent = 0;

    sensorData.dhtValid = false;
}


// =====================================================
// 10. DISPLAY SENSOR DATA
// =====================================================

void printSensorData() {

    Serial.println();
    Serial.println("======================================");

    Serial.println("       ESP32 SENSOR TRANSMITTER");

    Serial.println("======================================");

    Serial.print("Sequence Number: ");
    Serial.println(sensorData.sequence);


    // IR SENSOR

    Serial.println("\n--- IR OBSTACLE SENSOR ---");

    Serial.print("Obstacle Status: ");

    if (sensorData.obstacle) {

        Serial.println("OBSTACLE DETECTED!");

    } else {

        Serial.println("NO OBSTACLE");
    }


    // BMP280 SENSOR

    Serial.println("\n--- BMP280 SENSOR ---");

    if (sensorData.bmpValid) {

        Serial.print("Temperature: ");
        Serial.print(sensorData.bmpTemperature);
        Serial.println(" °C");

        Serial.print("Pressure: ");
        Serial.print(sensorData.pressure);
        Serial.println(" hPa");

        Serial.print("Altitude: ");
        Serial.print(sensorData.altitude);
        Serial.println(" metres");

    } else {

        Serial.println("BMP280 reading unavailable!");
    }

    Serial.println("\n======================================");
}


// =====================================================
// 11. ESP-NOW SEND CALLBACK
// =====================================================

void onDataSent(
    const uint8_t* macAddress,
    esp_now_send_status_t status
) {

    if (status == ESP_NOW_SEND_SUCCESS) {

        Serial.println("Delivery Status: SUCCESS");

    } else {

        Serial.println("Delivery Status: FAILED");
    }
}


// =====================================================
// 12. INITIALIZE ESP-NOW
// =====================================================

void initializeESPNow() {

    WiFi.mode(WIFI_STA);

    WiFi.disconnect();

    delay(200);

    Serial.print("Transmitter MAC: ");
    Serial.println(WiFi.macAddress());


    // Set Wi-Fi channel.

    if (
        esp_wifi_set_channel(
            WIFI_CHANNEL,
            WIFI_SECOND_CHAN_NONE
        ) != ESP_OK
    ) {

        Serial.println("Failed to set Wi-Fi channel!");

        while (true) {
            delay(1000);
        }
    }


    // Initialize ESP-NOW.

    if (esp_now_init() != ESP_OK) {

        Serial.println("ESP-NOW initialization failed!");

        while (true) {
            delay(1000);
        }
    }


    // Register send callback.

    esp_now_register_send_cb(onDataSent);


    // Configure receiver peer.

    esp_now_peer_info_t peerInfo = {};

    memcpy(
        peerInfo.peer_addr,
        receiverMAC,
        6
    );

    peerInfo.channel = WIFI_CHANNEL;

    peerInfo.encrypt = false;

    peerInfo.ifidx = WIFI_IF_STA;


    // Add receiver.

    if (esp_now_add_peer(&peerInfo) != ESP_OK) {

        Serial.println("Failed to add receiver!");

        while (true) {
            delay(1000);
        }
    }

    Serial.println("\nESP-NOW initialized successfully!");

    Serial.println("Receiver added successfully!");

    Serial.print("Wi-Fi Channel: ");
    Serial.println(WIFI_CHANNEL);
}


// =====================================================
// 13. SEND SENSOR DATA
// =====================================================

void sendSensorData() {

    esp_err_t result = esp_now_send(
        receiverMAC,
        (uint8_t*)&sensorData,
        sizeof(sensorData)
    );

    if (result == ESP_OK) {

        Serial.println("Sensor packet queued successfully.");

    } else {

        Serial.print("Transmission Error: ");
        Serial.println(result);
    }
}


// =====================================================
// 14. SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println("\n======================================");

    Serial.println(" ESP32 IR + BMP280 TRANSMITTER");

    Serial.println("======================================");


    // Validate receiver MAC address.

    if (
        strcmp(
            RECEIVER_MAC_ADDRESS,
            "PASTE_RECEIVER_MAC_HERE"
        ) == 0 ||

        !parseMACAddress(
            RECEIVER_MAC_ADDRESS,
            receiverMAC
        )
    ) {

        Serial.println("Invalid receiver MAC address!");

        Serial.println("Paste the correct receiver MAC.");

        while (true) {
            delay(1000);
        }
    }


    // Initialize IR sensor.

    pinMode(IR_PIN, INPUT);

    Serial.println("IR sensor initialized on GPIO 27.");


    // Initialize I2C.

    Wire.begin(BMP_SDA, BMP_SCL);


    // Initialize BMP280.

    if (bmp.begin(0x76)) {

        bmpAvailable = true;

        Serial.println("BMP280 detected at address 0x76!");

    } else if (bmp.begin(0x77)) {

        bmpAvailable = true;

        Serial.println("BMP280 detected at address 0x77!");

    } else {

        bmpAvailable = false;

        Serial.println("BMP280 not detected!");

        Serial.println("Check SDA, SCL, VCC and GND.");
    }


    // Configure BMP280 sampling.

    if (bmpAvailable) {

        bmp.setSampling(
            Adafruit_BMP280::MODE_NORMAL,
            Adafruit_BMP280::SAMPLING_X2,
            Adafruit_BMP280::SAMPLING_X16,
            Adafruit_BMP280::FILTER_X16,
            Adafruit_BMP280::STANDBY_MS_500
        );
    }


    // Initialize ESP-NOW.

    initializeESPNow();


    Serial.println("\n======================================");

    Serial.println("TRANSMITTER READY!");

    Serial.println("Sending IR + BMP280 data.");

    Serial.println("======================================");
}


// =====================================================
// 15. MAIN LOOP
// =====================================================

void loop() {

    // Read connected sensors.

    readSensors();


    // Print sensor readings.

    printSensorData();


    // Send data to receiver.

    sendSensorData();


    // Wait before next transmission.

    delay(TRANSMISSION_INTERVAL);
}