#!/usr/bin/env python3

import os
import threading
from datetime import datetime, timedelta, timezone
from flask import Flask, jsonify, render_template
from dotenv import load_dotenv
import firebase_admin
from firebase_admin import credentials, firestore

# Load secrets
load_dotenv("secrets.env")
FIREBASE_KEY = os.getenv("FIREBASE_KEY", "firebase-key.json")
cred = credentials.Certificate(FIREBASE_KEY)
firebase_admin.initialize_app(cred)
db = firestore.client()

app = Flask(__name__)

target_time = None
lock = threading.Lock()

def fetch_target_time():
    global target_time
    try:
        doc_date = db.collection("Flight").document("Date").get().to_dict()
        doc_time = db.collection("Flight").document("Time").get().to_dict()
        dt = datetime(
            year=doc_date["year"],
            month=doc_date["month"],
            day=doc_date["day"],
            hour=doc_time["liftoff_hour"],
            minute=doc_time["liftoff_minute"],
            tzinfo=timezone.utc
        )
        with lock:
            target_time = dt
        print(f"[countdown] Target time set to: {dt.isoformat()}")
    except Exception as e:
        print(f"[error] Failed to fetch countdown time: {e}")

@app.route("/")
def index():
    return render_template("index.html")

@app.route("/api/countdown")
def get_countdown():
    try:
        time_doc = db.collection("Flight").document("Time").get()
        date_doc = db.collection("Flight").document("Date").get()
        time_data = time_doc.to_dict()
        date_data = date_doc.to_dict()
        print("[debug] Firebase time data:", time_data)
        print("[debug] Firebase date data:", date_data)

        if not time_data or not date_data:
            return jsonify({"status": "error", "message": "No data"}), 404

        h = int(time_data.get("liftoff_hour", 0))
        m = int(time_data.get("liftoff_minute", 0))

        y = int(date_data.get("year", 1970))
        mo = int(date_data.get("month", 1))
        d = int(date_data.get("day", 1))

        target_time = datetime(y, mo, d, h, m, tzinfo=timezone.utc)

        return jsonify({"status": "ok", "target": target_time.isoformat()})
    except Exception as e:
        print("[error] Failed to fetch countdown:", e)
        return jsonify({"status": "error", "message": str(e)}), 500


def refresher():
    while True:
        fetch_target_time()
        threading.Event().wait(60)

threading.Thread(target=refresher, daemon=True).start()

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5050)
