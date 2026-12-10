from flask import Flask, jsonify, send_from_directory
import paho.mqtt.client as mqtt
import threading
import time

# -------------------------------------------------
# CONFIGURATION
# -------------------------------------------------
MQTT_BROKER = "192.168.1.112"  # IP of laptop running Mosquitto
MQTT_PORT = 1883


WEB_PORT = 5000
NODE_TIMEOUT = 10  # seconds without telemetry/status

app = Flask(__name__, static_folder=".")

lock = threading.Lock()
state = {
    "broker": "CONNECTING",
    "nodes": {
        1: {"online": False, "last_seen": None, "temperature": None, "humidity": None},
        2: {"online": False, "last_seen": None, "temperature": None, "pressure": None, "altitude": None},
        3: {"online": False, "last_seen": None, "obstacle": None},
    }
}

def on_connect(client, userdata, flags, rc):
    with lock:
        state["broker"] = "CONNECTED" if rc == 0 else "DISCONNECTED"
    if rc == 0:
        client.subscribe("swarm/node/+/telemetry")
        client.subscribe("swarm/node/+/status")
        print("Connected to MQTT. Subscribed to swarm telemetry and status.")

def on_disconnect(client, userdata, rc):
    with lock:
        state["broker"] = "DISCONNECTED"

def on_message(client, userdata, msg):
    topic_parts = msg.topic.split("/")
    if len(topic_parts) < 4:
        return

    try:
        node_id = int(topic_parts[2])
    except ValueError:
        return

    if node_id not in state["nodes"]:
        return

    payload = msg.payload.decode(errors="replace").strip()
    now = time.time()

    with lock:
        node = state["nodes"][node_id]

        if msg.topic.endswith("/status"):
            if payload == "ONLINE":
                node["online"] = True
                node["last_seen"] = now
            elif payload == "OFFLINE":
                node["online"] = False
            return

        if msg.topic.endswith("/telemetry"):
            node["online"] = True
            node["last_seen"] = now

            try:
                fields = payload.split(",")

                if node_id == 1 and fields[0] == "DHT11" and len(fields) >= 3:
                    node["temperature"] = float(fields[1])
                    node["humidity"] = float(fields[2])

                elif node_id == 2 and fields[0] == "BMP280" and len(fields) >= 4:
                    node["temperature"] = float(fields[1])
                    node["pressure"] = float(fields[2])
                    node["altitude"] = float(fields[3])

                elif node_id == 3:
                    if payload.upper() in ("DETECTED", "CLEAR"):
                        node["obstacle"] = payload.upper()
            except (ValueError, IndexError):
                print(f"Could not parse node {node_id} payload: {payload}")

def mqtt_worker():
    # Paho 2.x and 1.x compatibility
    try:
        client = mqtt.Client(
            mqtt.CallbackAPIVersion.VERSION1,
            client_id="SWARM_DASHBOARD_WEB"
        )
    except (AttributeError, TypeError):
        client = mqtt.Client(client_id="SWARM_DASHBOARD_WEB")

    client.on_connect = on_connect
    client.on_disconnect = on_disconnect
    client.on_message = on_message

    while True:
        try:
            client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
            client.loop_forever()
        except Exception as exc:
            with lock:
                state["broker"] = "DISCONNECTED"
            print(f"MQTT connection error: {exc}. Retrying in 3 seconds...")
            time.sleep(3)

@app.route("/")
def index():
    return send_from_directory(".", "index.html")

@app.route("/api/status")
def api_status():
    now = time.time()
    with lock:
        result = {
            "broker": state["broker"],
            "nodes": {}
        }

        for node_id, original in state["nodes"].items():
            node = dict(original)
            last_seen = node["last_seen"]

            # Automatically mark a node offline if it stops sending updates.
            if last_seen is None or now - last_seen > NODE_TIMEOUT:
                node["online"] = False

            node["last_seen_text"] = (
                f"{int(now - last_seen)}s ago" if last_seen else "No data received"
            )
            result["nodes"][str(node_id)] = node

    return jsonify(result)

if __name__ == "__main__":
    threading.Thread(target=mqtt_worker, daemon=True).start()
    print(f"Dashboard starting: http://localhost:{WEB_PORT}")
    app.run(host="0.0.0.0", port=WEB_PORT, debug=False)
