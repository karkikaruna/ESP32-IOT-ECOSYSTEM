#include <WiFi.h>
#include <PubSubClient.h>
// 0 = MASTER
// 1 = SLAVE 1 (DHT11)
// 2 = SLAVE 2 (BMP280)
// 3 = SLAVE 3 (IR SENSOR)

#define NODE_ROLE 0


#if NODE_ROLE == 1

#include <DHT.h>

#define DHT_PIN 4
#define DHT_TYPE DHT11

DHT dht(DHT_PIN, DHT_TYPE);

#elif NODE_ROLE == 2

#include <Wire.h>
#include <Adafruit_BMP280.h>

#define SDA_PIN 21
#define SCL_PIN 22

Adafruit_BMP280 bmp;

bool bmpAvailable = false;

#elif NODE_ROLE == 3

#define IR_PIN 27

#define IR_DETECTED_LEVEL LOW

#endif



const char* WIFI_SSID = "sixsensetech_dhrn_2.4";

const char* WIFI_PASSWORD = "Binam123@";



// Ubuntu laptop running Mosquitto

const char* MQTT_SERVER = "192.168.1.10";

const int MQTT_PORT = 1883;
WiFiClient espClient;

PubSubClient mqtt(espClient);

#if NODE_ROLE == 0

const int NODE_ID = 0;

const char* NODE_NAME = "MASTER";

#elif NODE_ROLE == 1

const int NODE_ID = 1;

const char* NODE_NAME = "DHT11_NODE";

#elif NODE_ROLE == 2

const int NODE_ID = 2;

const char* NODE_NAME = "BMP280_NODE";

#elif NODE_ROLE == 3

const int NODE_ID = 3;

const char* NODE_NAME = "IR_NODE";

#endif


const char* TELEMETRY_TOPIC = "swarm/node/+/telemetry";

const char* STATUS_TOPIC = "swarm/node/+/status";

String myTelemetryTopic =
    "swarm/node/" + String(NODE_ID) + "/telemetry";

String myStatusTopic =
    "swarm/node/" + String(NODE_ID) + "/status";


unsigned long lastPublish = 0;

const unsigned long PUBLISH_INTERVAL = 2000;


void connectWiFi() {

    if (WiFi.status() == WL_CONNECTED) {
        return;
    }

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

        Serial.print("IP Address: ");

        Serial.println(WiFi.localIP());

    }

    else {

        Serial.println("WiFi Connection Failed!");

    }
}



#if NODE_ROLE == 0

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

    Serial.println();

    Serial.println("================================");

    Serial.println("       SWARM MONITOR             ");

    Serial.println("================================");

    // Extract node ID

    int start = receivedTopic.indexOf("node/") + 5;

    int end = receivedTopic.indexOf("/", start);

    int nodeID = receivedTopic.substring(start, end).toInt();

    // Node status

    if (receivedTopic.endsWith("/status")) {

        Serial.print("NODE ");

        Serial.print(nodeID);

        Serial.print(" STATUS: ");

        Serial.println(message);

    }

    // Sensor information

    else if (receivedTopic.endsWith("/telemetry")) {

        Serial.print("SENSOR NODE: ");

        Serial.println(nodeID);

        if (nodeID == 1) {

            float temperature, humidity;

            if (sscanf(
                message.c_str(),
                "DHT11,%f,%f",
                &temperature,
                &humidity
            ) == 2) {

                Serial.print("Temperature: ");

                Serial.print(temperature);

                Serial.println(" C");

                Serial.print("Humidity: ");

                Serial.print(humidity);

                Serial.println(" %");

            }

        }

        else if (nodeID == 2) {

            float temperature, pressure, altitude;

            if (sscanf(
                message.c_str(),
                "BMP280,%f,%f,%f",
                &temperature,
                &pressure,
                &altitude
            ) == 3) {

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

        else if (nodeID == 3) {

            Serial.print("Obstacle Status: ");

            Serial.println(message);

        }

    }

    Serial.println("================================");

}

#endif


void connectMQTT() {

    if (mqtt.connected()) {
        return;
    }

    static unsigned long lastAttempt = 0;

    if (millis() - lastAttempt < 3000) {
        return;
    }

    lastAttempt = millis();

    Serial.println("Connecting to MQTT...");

    String clientID =
        "ESP32_SWARM_" + String(NODE_ID);

    bool connected;

#if NODE_ROLE == 0

    connected = mqtt.connect(clientID.c_str());

#else

    connected = mqtt.connect(
        clientID.c_str(),
        myStatusTopic.c_str(),
        1,
        true,
        "OFFLINE"
    );

#endif

    if (connected) {

        Serial.println("MQTT Connected!");

#if NODE_ROLE == 0

        // Master subscribes to all slave nodes

        mqtt.subscribe(TELEMETRY_TOPIC);

        mqtt.subscribe(STATUS_TOPIC);

        Serial.println("MASTER READY");

        Serial.println("Monitoring all three slave nodes.");

#else

        // Register node as online

        mqtt.publish(
            myStatusTopic.c_str(),
            "ONLINE",
            true
        );

        Serial.print("SLAVE CONNECTED: ");

        Serial.println(NODE_NAME);

#endif

    }

    else {

        Serial.print("MQTT Failed: ");

        Serial.println(mqtt.state());

    }

}


#if NODE_ROLE != 0

void publishSensorData() {

    if (!mqtt.connected()) {
        return;
    }

    char payload[100];


#if NODE_ROLE == 1

    float temperature = dht.readTemperature();

    float humidity = dht.readHumidity();

    if (isnan(temperature) || isnan(humidity)) {

        Serial.println("DHT11 reading failed!");

        return;

    }

    snprintf(
        payload,
        sizeof(payload),
        "DHT11,%.2f,%.2f",
        temperature,
        humidity
    );

    Serial.println("Publishing DHT11 data...");

    Serial.println(payload);



#elif NODE_ROLE == 2

    if (!bmpAvailable) {

        Serial.println("BMP280 unavailable!");

        return;

    }

    float temperature = bmp.readTemperature();

    float pressure = bmp.readPressure() / 100.0;

    float altitude = bmp.readAltitude(1013.25);

    snprintf(
        payload,
        sizeof(payload),
        "BMP280,%.2f,%.2f,%.2f",
        temperature,
        pressure,
        altitude
    );

    Serial.println("Publishing BMP280 data...");

    Serial.println(payload);

#elif NODE_ROLE == 3

    int irValue = digitalRead(IR_PIN);

    bool obstacle =
        (irValue == IR_DETECTED_LEVEL);

    snprintf(
        payload,
        sizeof(payload),
        "%s",
        obstacle ? "DETECTED" : "CLEAR"
    );

    Serial.println("Publishing IR sensor data...");

    Serial.println(payload);

#endif

    // Publish sensor information

    bool success = mqtt.publish(
        myTelemetryTopic.c_str(),
        payload,
        false
    );

    if (success) {

        Serial.println("Data transmitted successfully!");

    }

    else {

        Serial.println("Transmission failed!");

    }

}

#endif

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();

    Serial.println("================================");

    Serial.println("       ESP32 SWARM SYSTEM        ");

    Serial.println("================================");

    Serial.print("NODE: ");

    Serial.println(NODE_NAME);

#if NODE_ROLE == 1

    dht.begin();

    Serial.println("DHT11 initialized.");

#elif NODE_ROLE == 2

    Wire.begin(SDA_PIN, SCL_PIN);

    if (bmp.begin(0x76)) {

        bmpAvailable = true;

    }

    else if (bmp.begin(0x77)) {

        bmpAvailable = true;

    }

    if (bmpAvailable) {

        Serial.println("BMP280 initialized.");

    }

    else {

        Serial.println("BMP280 not detected!");

    }

#elif NODE_ROLE == 3

    pinMode(IR_PIN, INPUT);

    Serial.println("IR sensor initialized.");

#elif NODE_ROLE == 0

    Serial.println("Master initialized.");

    Serial.println("No sensor required.");

#endif

    connectWiFi();

    mqtt.setServer(MQTT_SERVER, MQTT_PORT);

#if NODE_ROLE == 0

    mqtt.setCallback(mqttCallback);

#endif

    mqtt.setBufferSize(512);

    connectMQTT();

}


void loop() {
    if (WiFi.status() != WL_CONNECTED) {

        connectWiFi();

    }
    if (WiFi.status() == WL_CONNECTED) {

        if (!mqtt.connected()) {

            connectMQTT();

        }

        else {

            mqtt.loop();

        }

    }

    // Sensor data transmission

#if NODE_ROLE != 0

    if (millis() - lastPublish >= PUBLISH_INTERVAL) {

        lastPublish = millis();

        publishSensorData();

    }

#endif

    delay(10);

}
