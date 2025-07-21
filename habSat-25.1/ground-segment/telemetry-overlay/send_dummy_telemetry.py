#!/usr/bin/env python3

import os
import time
import random
import threading
from datetime import datetime
from dotenv import load_dotenv
import firebase_admin
from firebase_admin import credentials, firestore

# === Load env and init Firebase ===
load_dotenv("secrets.env")
FIREBASE_KEY = os.getenv("FIREBASE_KEY", "firebase-key.json")
cred = credentials.Certificate(FIREBASE_KEY)
firebase_admin.initialize_app(cred)
db = firestore.client()

def now():
    return datetime.utcnow().isoformat() + "Z"

# === Grouped dummy data definitions ===

COLLECTIONS = {
    "CM5": {
        "interval": 6,
        "fields": lambda: {
            "cpu_temp": round(random.uniform(48, 58), 1),
            "wifi_rssi": random.randint(-80, -40),
        }
    },
    "Launch-Tower": {
        "interval": 5,
        "fields": lambda: {
            "neck-lift-g": random.randint(150, 500),  # grams
        }
    },
    "MCU1-GS-Remote": {
        "interval": 150,
        "fields": lambda: {
            "alt_m": random.randint(1000, 18000),
            "rssi": random.randint(-120, -90),
        }
    },
    "MCU1-GS-LS": {
        "interval": 160,
        "fields": lambda: {
            "alt_m": random.randint(1000, 18000),
            "rssi": random.randint(-120, -90),
        }
    },
    "MCU2": {
        "interval": 12,
        "fields": lambda: {
            "best_lat": round(random.uniform(46.95, 46.99), 6),
            "best_long": round(random.uniform(7.42, 7.46), 6),
            "temp": round(random.uniform(25, 40), 1),
        }
    },
}

# === One thread per collection ===

def send_collection_data(collection, interval, field_fn):
    while True:
        data = field_fn()
        ts = now()
        print(f"[{ts}] {collection} => {data}")
        db.collection(collection).document(ts).set(data)
        time.sleep(interval)

def run_grouped_senders():
    threads = []
    for collection, cfg in COLLECTIONS.items():
        t = threading.Thread(target=send_collection_data, args=(collection, cfg["interval"], cfg["fields"]))
        t.daemon = True
        t.start()
        threads.append(t)

    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("Stopping grouped dummy sender.")

if __name__ == "__main__":
    run_grouped_senders()