import paho.mqtt.client as mqtt
from datetime import datetime
from wapp import videoCall, audioCall

BROKER_IP = "192.168.1.116"
BROKER_PORT = 1883

TOPICS = [
    ("swarm/gas/data", 0),
    ("swarm/dht/data", 0),
    ("swarm/status/led", 0),
    ("swarm/status/gas", 0),
    ("swarm/status/dht", 0),
    ("swarm/heartbeat/led", 0),
    ("swarm/heartbeat/gas", 0),
    ("swarm/heartbeat/dht", 0),
    ("swarm/alarm", 0)
]


latest_data = {
    "gas": "Waiting for data...",
    "temperature": "Waiting for data...",
    "humidity": "Waiting for data...",
    "led_status": "Unknown",
    "gas_status": "Unknown",
    "dht_status": "Unknown",
    "alarm": "UNKNOWN"
}


def timestamp():
    return datetime.now().strftime("%Y-%m-%d %H:%M:%S")


def print_dashboard():
    print("\n" + "=" * 55)
    print("          ESP32 MQTT SENSOR MONITOR")
    print("=" * 55)

    print(f"Time          : {timestamp()}")

    print("-" * 55)
    print("SENSOR READINGS")
    print("-" * 55)

    print(f"Gas Value     : {latest_data['gas']}")
    print(f"Temperature   : {latest_data['temperature']}")
    print(f"Humidity      : {latest_data['humidity']}")

    print("-" * 55)
    print("DEVICE STATUS")
    print("-" * 55)

    print(f"LED ESP32     : {latest_data['led_status']}")
    print(f"Gas ESP32     : {latest_data['gas_status']}")
    print(f"DHT ESP32     : {latest_data['dht_status']}")

    print("-" * 55)
    print("EMERGENCY STATUS")
    print("-" * 55)

    print(f"Gas Alarm     : {latest_data['alarm']}")

    print("=" * 55)


def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code == 0:
        print("\nConnected to MQTT Broker!")
        print(f"Broker: {BROKER_IP}:{BROKER_PORT}")

        client.subscribe(TOPICS)

        print("Subscribed to all monitoring topics.")

    else:
        print("MQTT connection failed:", reason_code)


gas_call_triggered = False


def on_message(client, userdata, msg):
    global gas_call_triggered

    topic = msg.topic
    message = msg.payload.decode(errors="replace").strip()

    print(f"\n[{timestamp()}] Received: {topic} -> {message}")


    if topic == "swarm/gas/data":
        try:
            gas_value = int(float(message))
            latest_data["gas"] = gas_value

            if gas_value > 300 and not gas_call_triggered:

                gas_call_triggered = True

                print("\n" + "!" * 55)
                print("       GAS EMERGENCY DETECTED!")
                print("       GAS VALUE EXCEEDED 300!")
                print("       INITIATING VIDEO CALL...")
                print("!" * 55)

                try:
                    audioCall("9807850028")
                except Exception as error:
                    print("Audio call error:", error)

            elif gas_value <= 300:
                gas_call_triggered = False

        except ValueError:
            print("Invalid gas sensor value:", message)

    elif topic == "swarm/dht/data":
        try:
            import json

            if message.startswith("{"):
                data = json.loads(message)

                latest_data["temperature"] = data.get(
                    "temperature", "Waiting for data..."
                )

                latest_data["humidity"] = data.get(
                    "humidity", "Waiting for data..."
                )

            elif "Temperature:" in message and "Humidity:" in message:
                parts = message.split(",")

                latest_data["temperature"] = (
                    parts[0].replace("Temperature:", "").strip()
                )

                latest_data["humidity"] = (
                    parts[1].replace("Humidity:", "").strip()
                )

            else:
                print("Unrecognized DHT message format:", message)

        except (ValueError, IndexError, TypeError) as error:
            print("DHT parsing error:", error)

    elif topic == "swarm/status/led":
        latest_data["led_status"] = message

    elif topic == "swarm/status/gas":
        latest_data["gas_status"] = message

    elif topic == "swarm/status/dht":
        latest_data["dht_status"] = message
    elif topic == "swarm/alarm":
        latest_data["alarm"] = message

        if message == "GAS_DETECTED":
            print("\nGAS ALARM RECEIVED!")

        elif message == "GAS_NORMAL":
            print("\nGas level returned to normal.")


    elif topic.startswith("swarm/heartbeat/"):
        print("Heartbeat received:", message)

    print_dashboard()

def on_disconnect(client, userdata, disconnect_flags, reason_code, properties):
    print("\nDisconnected from MQTT broker:", reason_code)


client = mqtt.Client(
    mqtt.CallbackAPIVersion.VERSION2,
    client_id="PythonSensorMonitor"
)

client.on_connect = on_connect
client.on_message = on_message
client.on_disconnect = on_disconnect

client.reconnect_delay_set(min_delay=1, max_delay=30)

print("Starting ESP32 MQTT Monitor...")
print(f"Connecting to {BROKER_IP}:{BROKER_PORT}")

try:
    client.connect(BROKER_IP, BROKER_PORT, 60)
    client.loop_forever()

except KeyboardInterrupt:
    print("\nMonitoring stopped by user.")

except Exception as error:
    print("MQTT Error:", error)

finally:
    client.disconnect()
    print("MQTT monitor disconnected.")