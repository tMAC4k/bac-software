#!/usr/bin/env python3

import os
import toml
import threading
from collections import deque
from datetime import datetime, timezone
from dotenv import load_dotenv
from flask import Flask, render_template, jsonify

import firebase_admin
from firebase_admin import credentials, firestore

startup_time = datetime.now(timezone.utc)
doc_name = startup_time.isoformat().replace("+00:00", "Z")

CONFIG_FILE = "config.toml"
load_dotenv("secrets.env")

def load_config_with_env(path):
    config = toml.load(path)
    def expand(value):
        if isinstance(value, str):
            return os.path.expandvars(value)
        elif isinstance(value, list):
            return [expand(v) for v in value]
        elif isinstance(value, dict):
            return {k: expand(v) for k, v in value.items()}
        else:
            return value
    return {section: expand(settings) for section, settings in config.items()}

config = load_config_with_env(CONFIG_FILE)
FIREBASE_KEY = os.getenv("FIREBASE_KEY", "firebase-key.json")
cred = credentials.Certificate(FIREBASE_KEY)
firebase_admin.initialize_app(cred)
db = firestore.client()

app = Flask(__name__)

TELEMETRY_CONFIG = {
    "CM5": {
        "cpu_temp":  {"label": "CPU Temp", "unit": "°C", "priority": 3},
        "wifi_rssi": {"label": "Wi-Fi RSSI", "unit": "dBm", "priority": 4},
    },
    "Launch-Tower": {
        "neck-lift-g": {"label": "Neck Lift", "unit": "kg", "priority": 2, "transform": lambda g: round(max(g, 0) / 1000, 1)},
    },
    "MCU1-GS-Remote": {
        "alt_m": {"label": "Altitude", "unit": "m", "priority": 1},
        "rssi":  {"label": "LoRa RSSI", "unit": "dBm", "priority": 3},
    },
    "MCU1-GS-LS": {
        "alt_m": {"label": "Altitude", "unit": "m", "priority": 1},
        "rssi":  {"label": "LoRa RSSI", "unit": "dBm", "priority": 3},
    },
    "MCU2": {
        "best_lat":  {"label": "Latitude", "unit": "°", "priority": 3},
        "best_long": {"label": "Longitude", "unit": "°", "priority": 3},
        "temp":      {"label": "Internal Temp", "unit": "°C", "priority": 4},
    }
}

telemetry_queue = deque(maxlen=100)
lock = threading.Lock()
last_update_time = datetime.now(timezone.utc)

def listener_thread():
    def on_snapshot(unused, device, col_snapshot, changes, read_time):
        global last_update_time
        with lock:
            for change in changes:
                doc = change.document
                data = doc.to_dict()
                lat = data.get("best_lat")
                lon = data.get("best_long")
                combined = None
                if lat is not None and lon is not None and device == "MCU2":
                    combined = {
                        "label": "Coordinates",
                        "value": f"{round(lat,3)}°, {round(lon, 3)}°",
                        "unit": "",
                        "priority": 3,
                        "source": device,
                        "timestamp": doc.id
                    }
                    telemetry_queue.append(combined)
                    continue

                for key, value in data.items():
                    if key in TELEMETRY_CONFIG.get(device, {}):
                        try:
                            cfg = TELEMETRY_CONFIG[device][key]
                            val = cfg["transform"](value) if "transform" in cfg else value
                            if isinstance(val, (int, float)) and key not in ("best_lat", "best_long"):
                                val = round(val, 2)
                            entry = {
                                "label": cfg["label"],
                                "value": val,
                                "unit": cfg["unit"],
                                "priority": cfg["priority"],
                                "source": device,
                                "timestamp": doc.id
                            }
                            telemetry_queue.append(entry)
                        except Exception as e:
                            print(f"[error] Failed to parse {key} from {device}: {e}")

                last_update_time = datetime.now(timezone.utc)

    def make_callback(device):
        def callback(col_snapshot, changes, read_time):
            if changes:
                print(f"[listener] Received {len(changes)} change(s) for {device}")
            on_snapshot(None, device, col_snapshot, changes, read_time)
        return callback

    for device in TELEMETRY_CONFIG.keys():
        doc_ref_threshold = db.collection(device).document(doc_name)
        col_ref = db.collection(device).where("__name__", ">", doc_ref_threshold)
        col_ref.on_snapshot(make_callback(device))

threading.Thread(target=listener_thread, daemon=True).start()
print("[listener] Firestore listeners started.")

@app.route("/")
def index():
    return render_template("index.html")

@app.route("/api/telemetry")
def get_telemetry():
    now = datetime.now(timezone.utc)
    with lock:
        if (now - last_update_time).total_seconds() > 10:
            return jsonify([{
                "label": "LOS",
                "value": "",
                "unit": "",
                "priority": 0,
                "source": "",
                "timestamp": now.isoformat()
            }])
        result = list(telemetry_queue)
        telemetry_queue.clear()
    result.sort(key=lambda e: e["priority"])
    return jsonify(result)

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)

