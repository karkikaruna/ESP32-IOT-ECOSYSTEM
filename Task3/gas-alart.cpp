#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>


#define ROLE_MASTER 1
#define ROLE_LED    2
#define ROLE_GAS    3
#define ROLE_DHT    4

// CHANGE THIS FOR EACH ESP32

#define DEVICE_ROLE ROLE_MASTER

const char* WIFI_SSID = "sixsensetech_dhrn_2.4";
const char* WIFI_PASSWORD = "Binam123@";

// Ubuntu laptop running Mosquitto
const char* MQTT_BROKER_IP = "192.168.1.116";

const uint16_t MQTT_PORT = 1883;


#define LED_PIN 25
#define GAS_PIN 34
#define DHT_PIN 4

#define DHT_TYPE DHT11

const int GAS_THRESHOLD = 500;
const unsigned long MQTT_INTERVAL = 3000;

const unsigned long GAS_INTERVAL = 500;
const unsigned long DHT_INTERVAL = 2500;
const unsigned long LED_INTERVAL = 300;

const unsigned long HEARTBEAT_INTERVAL = 3000;


const unsigned long SLAVE_TIMEOUT = 10000;


// Sensor data
const char* GAS_TOPIC = "swarm/gas/data";
const char* DHT_TOPIC = "swarm/dht/data";

// LED command
const char* LED_TOPIC = "swarm/command/led";

// Slave status topics
const char* LED_STATUS_TOPIC = "swarm/status/led";
const char* GAS_STATUS_TOPIC = "swarm/status/gas";
const char* DHT_STATUS_TOPIC = "swarm/status/dht";

// Heartbeat topics
const char* LED_HEARTBEAT_TOPIC = "swarm/heartbeat/led";
const char* GAS_HEARTBEAT_TOPIC = "swarm/heartbeat/gas";
const char* DHT_HEARTBEAT_TOPIC = "swarm/heartbeat/dht";

// =====================================================
// 6. GLOBAL OBJECTS
// =====================================================

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

DHT dht(DHT_PIN, DHT_TYPE);

bool alarmActive = false;
bool ledState = false;

unsigned long lastMQTTAttempt = 0;
unsigned long lastPublish = 0;
unsigned long lastBlink = 0;
unsigned long lastHeartbeat = 0;

bool mqttAttempted = false;

IPAddress brokerIP;

// =====================================================
// 7. MASTER SLAVE MONITORING
// =====================================================

#if DEVICE_ROLE == ROLE_MASTER

struct SlaveStatus {

    const char* name;
    const char* statusTopic;
    const char* heartbeatTopic;

    bool online;
    unsigned long lastSeen;
};

SlaveStatus slaves[] = {

    {
        "LED_SLAVE",
        LED_STATUS_TOPIC,
        LED_HEARTBEAT_TOPIC,
        false,
        0
    },

    {
        "GAS_SLAVE",
        GAS_STATUS_TOPIC,
        GAS_HEARTBEAT_TOPIC,
        false,
        0
    },

    {
        "DHT_SLAVE",
        DHT_STATUS_TOPIC,
        DHT_HEARTBEAT_TOPIC,
        false,
        0
    }

};

const int SLAVE_COUNT = 3;

void updateSlaveStatus(int index, bool online) {

    if (slaves[index].online == online) {
        return;
    }

    slaves[index].online = online;

    Serial.println("\n================================");

    Serial.print("DEVICE: ");
    Serial.println(slaves[index].name);

    Serial.print("STATUS: ");

    if (online) {

        Serial.println("ONLINE");

    }

    else {

        Serial.println("OFFLINE");

    }

    Serial.println("================================");
}

// Display all slave statuses

void printAllSlaveStatus() {

    Serial.println("\n========== SLAVE STATUS ==========");

    for (int i = 0; i < SLAVE_COUNT; i++) {

        Serial.print(slaves[i].name);
        Serial.print(" : ");

        Serial.println(
            slaves[i].online ? "ONLINE" : "OFFLINE"
        );
    }

    Serial.println("==================================");
}

// Check heartbeat timeout

void checkSlaveTimeouts() {

    unsigned long now = millis();

    for (int i = 0; i < SLAVE_COUNT; i++) {

        if (slaves[i].online &&
            now - slaves[i].lastSeen > SLAVE_TIMEOUT) {

            updateSlaveStatus(i, false);

            Serial.print(slaves[i].name);
            Serial.println(" heartbeat timeout!");
        }
    }
}

#endif

// =====================================================
// 8. DEVICE NAME
// =====================================================

String getNodeName() {

#if DEVICE_ROLE == ROLE_MASTER

    return "MASTER";

#elif DEVICE_ROLE == ROLE_LED

    return "LED_SLAVE";

#elif DEVICE_ROLE == ROLE_GAS

    return "GAS_SLAVE";

#elif DEVICE_ROLE == ROLE_DHT

    return "DHT_SLAVE";

#else

    return "UNKNOWN";

#endif

}

// =====================================================
// 9. DEVICE MQTT TOPICS
// =====================================================

const char* getStatusTopic() {

#if DEVICE_ROLE == ROLE_LED

    return LED_STATUS_TOPIC;

#elif DEVICE_ROLE == ROLE_GAS

    return GAS_STATUS_TOPIC;

#elif DEVICE_ROLE == ROLE_DHT

    return DHT_STATUS_TOPIC;

#else

    return "";

#endif

}

const char* getHeartbeatTopic() {

#if DEVICE_ROLE == ROLE_LED

    return LED_HEARTBEAT_TOPIC;

#elif DEVICE_ROLE == ROLE_GAS

    return GAS_HEARTBEAT_TOPIC;

#elif DEVICE_ROLE == ROLE_DHT

    return DHT_HEARTBEAT_TOPIC;

#else

    return "";

#endif

}

// =====================================================
// 10. WIFI CONNECTION
// =====================================================

void connectWiFi() {

    Serial.println("\nConnecting to Wi-Fi...");

    WiFi.mode(WIFI_STA);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    while (WiFi.status() != WL_CONNECTED) {

        delay(500);

        Serial.print(".");
    }

    Serial.println("\nWi-Fi Connected!");

    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());

    Serial.print("MQTT Broker IP: ");
    Serial.println(MQTT_BROKER_IP);
}

// =====================================================
// 11. MQTT CALLBACK
// =====================================================

void mqttCallback(
    char* topic,
    byte* payload,
    unsigned int length
) {

    String message = "";

    for (unsigned int i = 0; i < length; i++) {

        message += (char)payload[i];
    }

    String receivedTopic = String(topic);

// =====================================================
// MASTER CALLBACK
// =====================================================

#if DEVICE_ROLE == ROLE_MASTER

    // ---------------------------------------------
    // RECEIVE GAS SENSOR DATA
    // ---------------------------------------------

    if (receivedTopic == GAS_TOPIC) {

        int gasValue = message.toInt();

        Serial.print("Gas Reading: ");
        Serial.println(gasValue);

        bool newAlarm = gasValue >= GAS_THRESHOLD;

        if (newAlarm != alarmActive) {

            alarmActive = newAlarm;

            mqtt.publish(
                LED_TOPIC,
                alarmActive ? "ON" : "OFF",
                true
            );

            Serial.println(
                alarmActive ?
                "GAS WARNING!" :
                "Gas level normal."
            );
        }
    }

    // ---------------------------------------------
    // RECEIVE DHT SENSOR DATA
    // ---------------------------------------------

    else if (receivedTopic == DHT_TOPIC) {

        Serial.print("DHT11 Data: ");
        Serial.println(message);
    }

    // ---------------------------------------------
    // RECEIVE SLAVE STATUS
    // ---------------------------------------------

    for (int i = 0; i < SLAVE_COUNT; i++) {

        if (receivedTopic == slaves[i].statusTopic) {

            bool online = (message == "ONLINE");

            slaves[i].lastSeen = millis();

            updateSlaveStatus(i, online);

            if (online) {

                Serial.print(slaves[i].name);
                Serial.println(" connected to MQTT!");
            }

            else {

                Serial.print(slaves[i].name);
                Serial.println(" disconnected from MQTT!");
            }

            break;
        }
    }

    // ---------------------------------------------
    // RECEIVE HEARTBEAT
    // ---------------------------------------------

    for (int i = 0; i < SLAVE_COUNT; i++) {

        if (receivedTopic == slaves[i].heartbeatTopic) {

            slaves[i].lastSeen = millis();

            updateSlaveStatus(i, true);

            break;
        }
    }

// =====================================================
// LED SLAVE CALLBACK
// =====================================================

#elif DEVICE_ROLE == ROLE_LED

    if (receivedTopic == LED_TOPIC) {

        if (message == "ON") {

            alarmActive = true;

            Serial.println("Gas Alarm ON!");
        }

        else if (message == "OFF") {

            alarmActive = false;

            ledState = false;

            digitalWrite(LED_PIN, LOW);

            Serial.println("Gas Alarm OFF!");
        }
    }

#endif

}

// =====================================================
// 12. MQTT CONNECTION
// =====================================================

void connectMQTT() {

    if (mqtt.connected()) {
        return;
    }

    unsigned long now = millis();

    if (mqttAttempted &&
        now - lastMQTTAttempt < MQTT_INTERVAL) {

        return;
    }

    lastMQTTAttempt = now;

    mqttAttempted = true;

    String clientID =
        getNodeName() + "_" +
        String((uint32_t)ESP.getEfuseMac(), HEX);

    Serial.println("\nConnecting to MQTT Broker...");

    bool connected = false;

// =====================================================
// MASTER CONNECTION
// =====================================================

#if DEVICE_ROLE == ROLE_MASTER

    connected = mqtt.connect(clientID.c_str());

// =====================================================
// SLAVE CONNECTION WITH LAST WILL
// =====================================================

#else

    // If this slave disconnects unexpectedly,
    // Mosquitto automatically publishes OFFLINE.

    connected = mqtt.connect(

        clientID.c_str(),

        getStatusTopic(),

        1,

        true,

        "OFFLINE"
    );

#endif

    if (connected) {

        Serial.println("MQTT Connected!");

// =====================================================
// MASTER SUBSCRIPTIONS
// =====================================================

#if DEVICE_ROLE == ROLE_MASTER

        mqtt.subscribe(GAS_TOPIC);

        mqtt.subscribe(DHT_TOPIC);

        mqtt.subscribe(LED_STATUS_TOPIC);

        mqtt.subscribe(GAS_STATUS_TOPIC);

        mqtt.subscribe(DHT_STATUS_TOPIC);

        mqtt.subscribe(LED_HEARTBEAT_TOPIC);

        mqtt.subscribe(GAS_HEARTBEAT_TOPIC);

        mqtt.subscribe(DHT_HEARTBEAT_TOPIC);

        mqtt.publish(
            LED_TOPIC,
            alarmActive ? "ON" : "OFF",
            true
        );

        Serial.println("MASTER READY!");

        printAllSlaveStatus();

// =====================================================
// LED SLAVE
// =====================================================

#elif DEVICE_ROLE == ROLE_LED

        mqtt.subscribe(LED_TOPIC);

        mqtt.publish(
            getStatusTopic(),
            "ONLINE",
            true
        );

        Serial.println("LED SLAVE READY!");

// =====================================================
// GAS SLAVE
// =====================================================

#elif DEVICE_ROLE == ROLE_GAS

        mqtt.publish(
            getStatusTopic(),
            "ONLINE",
            true
        );

        Serial.println("GAS SENSOR READY!");

// =====================================================
// DHT SLAVE
// =====================================================

#elif DEVICE_ROLE == ROLE_DHT

        mqtt.publish(
            getStatusTopic(),
            "ONLINE",
            true
        );

        Serial.println("DHT SENSOR READY!");

#endif

    }

    else {

        Serial.print("MQTT Connection Failed. State: ");

        Serial.println(mqtt.state());
    }

}



#if DEVICE_ROLE != ROLE_MASTER

void publishHeartbeat() {

    if (!mqtt.connected()) {
        return;
    }

    unsigned long now = millis();

    if (now - lastHeartbeat >= HEARTBEAT_INTERVAL) {

        lastHeartbeat = now;

        mqtt.publish(
            getHeartbeatTopic(),
            "1",
            false
        );
    }
}

#endif



#if DEVICE_ROLE == ROLE_GAS

void publishGas() {

    int gasValue = analogRead(GAS_PIN);

    Serial.print("Gas Value: ");

    Serial.println(gasValue);

    if (mqtt.connected()) {

        char payload[16];

        snprintf(
            payload,
            sizeof(payload),
            "%d",
            gasValue
        );

        mqtt.publish(
            GAS_TOPIC,
            payload
        );
    }
}

#endif


#if DEVICE_ROLE == ROLE_DHT

void publishDHT() {

    float temperature = dht.readTemperature();

    float humidity = dht.readHumidity();

    if (isnan(temperature) || isnan(humidity)) {

        Serial.println("DHT11 Reading Failed!");

        return;
    }

    Serial.print("Temperature: ");

    Serial.print(temperature);

    Serial.print(" C | Humidity: ");

    Serial.print(humidity);

    Serial.println(" %");

    if (mqtt.connected()) {

        char payload[80];

        snprintf(

            payload,

            sizeof(payload),

            "Temperature: %.1f C, Humidity: %.1f %%",

            temperature,

            humidity
        );

        mqtt.publish(
            DHT_TOPIC,
            payload
        );
    }
}

#endif


#if DEVICE_ROLE == ROLE_LED

void updateLED() {

    if (alarmActive) {

        if (millis() - lastBlink >= LED_INTERVAL) {

            lastBlink = millis();

            ledState = !ledState;

            digitalWrite(
                LED_PIN,
                ledState ? HIGH : LOW
            );
        }
    }
}

#endif



void maintainWiFi() {

    if (WiFi.status() == WL_CONNECTED) {
        return;
    }

    Serial.println("\nWi-Fi Disconnected!");

    mqtt.disconnect();

    Serial.println("Reconnecting to Wi-Fi...");

    WiFi.reconnect();
}



void setup() {

    Serial.begin(115200);

    delay(500);

    Serial.println("\n================================");

    Serial.println("       ESP32 MQTT SWARM");

    Serial.println("================================");

    Serial.print("Device: ");

    Serial.println(getNodeName());


#if DEVICE_ROLE == ROLE_LED

    pinMode(LED_PIN, OUTPUT);

    digitalWrite(LED_PIN, LOW);

#elif DEVICE_ROLE == ROLE_GAS

    pinMode(GAS_PIN, INPUT);

    analogReadResolution(12);

#elif DEVICE_ROLE == ROLE_DHT

    dht.begin();

#endif


    brokerIP.fromString(MQTT_BROKER_IP);

    mqtt.setServer(brokerIP, MQTT_PORT);

    mqtt.setCallback(mqttCallback);

    mqtt.setBufferSize(256);

    mqtt.setKeepAlive(10);



    connectWiFi();

    connectMQTT();

}


void loop() {

    // ---------------------------------------------
    // MAINTAIN WIFI
    // ---------------------------------------------

    maintainWiFi();

    if (WiFi.status() != WL_CONNECTED) {

        delay(100);

        return;
    }

    // ---------------------------------------------
    // MAINTAIN MQTT
    // ---------------------------------------------

    if (!mqtt.connected()) {

        connectMQTT();
    }

    else {

        mqtt.loop();
    }

    unsigned long now = millis();

// =====================================================
// MASTER MONITORING
// =====================================================

#if DEVICE_ROLE == ROLE_MASTER

    checkSlaveTimeouts();

// =====================================================
// GAS SLAVE
// =====================================================

#elif DEVICE_ROLE == ROLE_GAS

    if (now - lastPublish >= GAS_INTERVAL) {

        lastPublish = now;

        publishGas();
    }

// =====================================================
// DHT SLAVE
// =====================================================

#elif DEVICE_ROLE == ROLE_DHT

    if (now - lastPublish >= DHT_INTERVAL) {

        lastPublish = now;

        publishDHT();
    }

// =====================================================
// LED SLAVE
// =====================================================

#elif DEVICE_ROLE == ROLE_LED

    updateLED();

#endif

// =====================================================
// HEARTBEAT FOR ALL SLAVES
// =====================================================

#if DEVICE_ROLE != ROLE_MASTER

    publishHeartbeat();

#endif

    delay(5);
}




// [env:esp32dev]
// platform = espressif32
// board = esp32dev
// framework = arduino

// monitor_speed = 115200

// lib_deps =
//     knolleary/PubSubClient
//     adafruit/DHT sensor library
//     adafruit/Adafruit Unified Sensor

