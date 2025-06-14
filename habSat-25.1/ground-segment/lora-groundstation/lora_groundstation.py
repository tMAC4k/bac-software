#!/usr/bin/env python3

import os
import time
import cbor2
import toml
import socket
from datetime import datetime
from dotenv import load_dotenv
from SX127x.LoRa import LoRa
from SX127x.board_config import BOARD
from SX127x.constants import MODE, BW, CODING_RATE

import firebase_admin
from firebase_admin import credentials, firestore

# === Load config and env ===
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

BASE_DIR = config["general"].get("base_dir", "/home/pi/lora_data")
BOARD_NAME = config["general"].get("board_name", "LoRaRX")
COLLECTION = BOARD_NAME  # Same name as board

FIREBASE_KEY = os.getenv("FIREBASE_KEY", "firebase-key.json")

# === Init Firebase ===
cred = credentials.Certificate(FIREBASE_KEY)
firebase_admin.initialize_app(cred)
db = firestore.client()

# === Log folder setup ===
os.makedirs(BASE_DIR, exist_ok=True)
boot_ids = [int(f.split("_")[1]) for f in os.listdir(BASE_DIR) if f.startswith("boot_") and f.split("_")[1].isdigit()]
boot_id = max(boot_ids) + 1 if boot_ids else 1
boot_folder = os.path.join(BASE_DIR, f"boot_{boot_id:03}")
os.makedirs(boot_folder)
log_file = os.path.join(boot_folder, f"log_{BOARD_NAME}_{boot_id:04}.txt")

def log_and_print(line):
    print(line)
    with open(log_file, "a") as f:
        f.write(line + "\n")

def check_connection():
    try:
        socket.create_connection(("8.8.8.8", 53), timeout=2)
        return True
    except OSError:
        return False

# === LoRa Receiver ===
class PyLoRaReceiver(LoRa):
    def __init__(self, verbose=False):
        super().__init__(verbose)
        self.set_mode(MODE.SLEEP)
        self.set_freq(868.0)
        self.set_bw(BW.BW125)
        self.set_spreading_factor(12)
        self.set_coding_rate(CODING_RATE.CR4_5)
        self.set_rx_crc(True)
        self.set_preamble(8)
        self.set_mode(MODE.RXCONT)

    def on_rx_done(self):
        self.clear_irq_flags(0x40)
        payload = self.read_payload(nocheck=True)
        b = bytes(payload)
        ts = datetime.utcnow().isoformat() + "Z"

        print(f"\n[{ts}] Raw bytes: {b} (hex: {b.hex()})")
        print(f"RSSI: {self.get_rssi_value()} dBm, SNR: {self.get_pkt_snr_value()} dB")

        try:
            altitude = cbor2.loads(b)
            approx_alt = altitude * 10
            rssi = self.get_rssi_value()
            snr = self.get_pkt_snr_value()
            payload_len = len(b)
            freq = self.get_freq()

            cfg1 = self.get_modem_config_1()
            cfg2 = self.get_modem_config_2()
            sf_val = cfg2["spreading_factor"] + 6  # SF range: 6?12
            bw_code = cfg1["bw"]
            bw_str = BW.lookup[bw_code]            # e.g. '125kHz'
            #bw_hz = int(bw_str.strip("BW")) * 1000 if "kHz" in bw_str else None

            data = {
                "boot": boot_id,
                "alt_raw": altitude,
                "alt_m": approx_alt,
                "rssi": rssi,
                "snr": snr,
                "payload_len": payload_len,
                "sf": sf_val,
                #"bw_code": bw_code,
                "bw_str": bw_str,
                #"bw_hz": bw_hz,
                "freq_mhz": freq
            }


            logstring = f"{ts}, "
            logstring += ", ".join([f"{k}={v}" for k, v in data.items()]) 
            log_and_print(logstring)

            if check_connection():
                db.collection(COLLECTION).document(ts).set(data)
                print("[firebase] Data uploaded.")
            else:
                print("[firebase] Skipped upload (no connection).")

        except Exception as e:
            log_and_print(f"[decode] Failed to decode CBOR: {e}")

        self.set_mode(MODE.SLEEP)
        self.set_mode(MODE.RXCONT)

# === Main ===
if __name__ == "__main__":
    try:
        BOARD.setup()
    except RuntimeError:
        print("Skipping BOARD.setup() due to GPIO conflict.")

    print(f"Boot {boot_id:03} started. Listening for LoRa packets...")

    lora = PyLoRaReceiver(verbose=False)

    try:
        while True:
            time.sleep(0.1)
    except KeyboardInterrupt:
        print("Stopping...")
        lora.set_mode(MODE.SLEEP)
        try:
            BOARD.teardown()
        except RuntimeError:
            pass

