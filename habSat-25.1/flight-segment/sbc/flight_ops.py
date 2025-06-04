#!/usr/bin/env python3

import os
import time
import toml
import socket
import subprocess
from dotenv import load_dotenv
from datetime import datetime, timedelta
from smbus2 import SMBus
import threading
import bno086
from picamera2 import Picamera2
from picamera2.encoders import JpegEncoder, H264Encoder, Quality
from picamera2.outputs import FileOutput, FfmpegOutput
import firebase_admin
from firebase_admin import credentials, firestore, storage

# === Load Config and Environment ===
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

# Load and expand config
config = load_config_with_env(CONFIG_FILE)

# Extract fields (now properly expanded)
BASE_DIR = config["general"].get("base_dir", "/home/pi/flight_data")
DISK_USAGE_THRESHOLD = config["general"].get("disk_usage_threshold", 0.10)
BOARD_NAME = config["general"].get("board_name", "CM5")
FIREBASE_KEY = os.getenv("FIREBASE_KEY", "firebase-key.json")
FIREBASE_BUCKET = os.getenv("FIREBASE_BUCKET", None)

logging_rates = config["logging"]
stream_cfg = config["stream"]
still_cfg = config.get("stills", {})
sim_cfg = config.get("simulation", {})
flight_cfg = config.get("flight", {})

last_reported_phase = None

# === Cam Settings Maps ===
AWB_MODES = {
    "auto": 0,
    "tungsten": 1,
    "fluorescent": 2,
    "indoor": 3,
    "daylight": 4,
    "cloudy": 5,
    "custom": 6,
    "off": 7
}

NR_MODES = {
    "off": 0,
    "fast": 1,
    "high_quality": 2
}

EXPOSURE_MODES = {
    "normal": 0,
    "short": 1,
    "long": 2,
    "custom": 3
}

METERING_MODES = {
    "centre": 0,
    "spot": 1,
    "average": 2,
    "matrix": 3
}

# === Create Boot Folder Structure ===
os.makedirs(BASE_DIR, exist_ok=True)
boot_ids = [int(f.split("_")[1]) for f in os.listdir(BASE_DIR) if f.startswith("boot_") and f.split("_")[1].isdigit()]
boot_id = max(boot_ids) + 1 if boot_ids else 1
boot_folder = os.path.join(BASE_DIR, f"boot_{boot_id:03}")
os.makedirs(boot_folder)
log_dir = os.path.join(boot_folder, "logs")
os.makedirs(log_dir)
cam0_dir = os.path.join(boot_folder, "cam0")
os.makedirs(cam0_dir)
cam1_dir = os.path.join(boot_folder, "cam1")
os.makedirs(cam1_dir)

# === Log File Setup ===
log_prefix = f"log_{BOARD_NAME}_"
log_file = os.path.join(log_dir, f"{log_prefix}{boot_id:04}.txt")

def log_line(timestamp, data, bus):
    if bno086.init_bno086(bus):
        imu_data = bno086.read_bno086(bus)
        data.update(imu_data)
    line = f"{timestamp}"
    for k, v in data.items():
        if v is not None:
            line += f", {k}={v}"
    print(f"LOG: {line}")
    with open(log_file, "a") as f:
        f.write(line + "\n")
        os.sync()
        

# === Initialize Firebase ===
cred = credentials.Certificate(FIREBASE_KEY)

db = None
try:
    if not firebase_admin._apps:
        firebase_admin.initialize_app(cred, {
            "storageBucket": FIREBASE_BUCKET
        })
    db = firestore.client()
except Exception as e:
    print("Unable to initialize Firebase:", e)

# === Utility ===
def current_iso8601():
    return datetime.utcnow().strftime("%Y-%m-%dT%H:%M:%SZ")

def get_unique_filename(base_path):
    if not os.path.exists(base_path):
        return base_path

    base, ext = os.path.splitext(base_path)
    i = 1
    while True:
        candidate = f"{base}_{i}{ext}"
        if not os.path.exists(candidate):
            return candidate
        i += 1

def get_cpu_temp():
    try:
        with open("/sys/class/thermal/thermal_zone0/temp", "r") as f:
            return float(f.read().strip()) / 1000.0
    except:
        return None

def get_wifi_rssi():
    try:
        result = subprocess.check_output(["iwconfig"], stderr=subprocess.DEVNULL).decode()
        for line in result.splitlines():
            if "Signal level" in line:
                parts = line.strip().split("Signal level=")
                if len(parts) > 1:
                    return int(parts[1].split()[0])
    except:
        return None
    
def get_cpu_load():
    try:
        return os.getloadavg()[0]
    except:
        return None

def get_ram_usage():
    try:
        with open('/proc/meminfo') as f:
            lines = f.readlines()
        mem_total = int(next(l for l in lines if 'MemTotal' in l).split()[1])
        mem_available = int(next(l for l in lines if 'MemAvailable' in l).split()[1])
        return (mem_total - mem_available) / mem_total
    except:
        return None

def get_disk_usage():
    try:
        stat = os.statvfs(BASE_DIR)
        return 1 - (stat.f_bavail / stat.f_blocks)
    except:
        return None

def get_cpu_freq():
    try:
        with open('/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq') as f:
            return int(f.read()) / 1000
    except:
        return None

def get_uptime():
    with open("/proc/uptime", "r") as f:
        uptime_seconds = float(f.readline().split()[0])
    return round(uptime_seconds, 1)

def upload_log(data):
    if db:    
        try:
            timestamp = current_iso8601()
            doc_ref = db.collection(BOARD_NAME).document(str(timestamp))
            doc_ref.set(data)
            print(f"[firebase] Uploaded log at {timestamp}")
        except Exception as e:
            print(f"[firebase] Upload failed: {e}")
    else:
        print("Firebase not initialized for log upload.")

def upload_image(local_path, remote_path):
    try:
        bucket = storage.bucket()
        blob = bucket.blob(remote_path)
        blob.upload_from_filename(local_path)
        print(f"[upload] Uploaded {local_path} to Firebase Storage at {remote_path}")
    except Exception as e:
        print(f"[upload] Failed to upload {local_path}: {e}")

    
# === INA260 ===
INA260_ADDRESSES = [0x40, 0x41]

def read_ina260(bus, address):
    try:
        voltage_raw = bus.read_word_data(address, 0x02)
        current_raw = bus.read_word_data(address, 0x01)
        voltage = ((voltage_raw >> 8) | ((voltage_raw & 0xFF) << 8)) * 1.25 / 1000
        current = ((current_raw >> 8) | ((current_raw & 0xFF) << 8)) * 1.25 / 1000
        return voltage, current
    except:
        return None, None

# === Wi-Fi Check ===
def wifi_connected():
    try:
        socket.create_connection(("8.8.8.8", 53), timeout=2)
        return True
    except OSError:
        return False

## === Flight Phase Detection ===
def get_current_phase():
    countdown_hour = flight_cfg.get("countdown_hour", 11)
    countdown_minute = flight_cfg.get("countdown_minute", 50)
    liftoff_hour = flight_cfg.get("liftoff_hour", 12)
    liftoff_minute = flight_cfg.get("liftoff_minute", 0)

    # Simulation override
    if sim_cfg.get("enabled", False):
        phase = sim_cfg.get("force_phase")
        if phase in ("ground", "countdown", "flight", "los"):
            if getattr(get_current_phase, "_last", None) != phase:
                print(f"[sim mode] Forced phase: {phase}")
                get_current_phase._last = phase
            return phase

    now = datetime.utcnow()
    hour, minute, second = now.hour, now.minute, now.second
    current_time = timedelta(hours=hour, minutes=minute, seconds=second)
    countdown_time = timedelta(hours=countdown_hour, minutes=countdown_minute)
    liftoff_time = timedelta(hours=liftoff_hour, minutes=liftoff_minute)

    # Determine phase
    if not wifi_connected():
        phase = "los"
        next_phase = None
    elif current_time >= liftoff_time:
        phase = "flight"
        next_phase = "los"
    elif current_time >= countdown_time:
        phase = "countdown"
        next_phase = "flight"
    else:
        phase = "ground"
        next_phase = "countdown"

    if getattr(get_current_phase, "_last", None) != phase:
        print(f"[live mode] Current phase: {phase}")
        get_current_phase._last = phase

        # Print time until next phase if known
        if next_phase == "countdown":
            delta = countdown_time - current_time
            print(f"Next phase: countdown in {int(delta.total_seconds() // 60)} min")
        elif next_phase == "flight":
            delta = liftoff_time - current_time
            if delta.total_seconds() <= 10:
                print(f"Launch in {int(delta.total_seconds())} seconds!")
            else:
                print(f"Next phase: flight in {int(delta.total_seconds() // 60)} min")

    # Special: 10-second countdown before liftoff
    if countdown_time <= current_time < liftoff_time:
        delta = liftoff_time - current_time
        if 0 < delta.total_seconds() <= 10:
            print(f"COUNTDOWN: T-{int(delta.total_seconds())} sec")

    return phase


# === Logging Thread ===
def logging_loop():
    with SMBus(1) as bus:
        last_phase = None
        last_log = 0
        while True:
            phase = get_current_phase()
            if phase != last_phase:
                print(f"Entering phase: {phase}")
                last_phase = phase
            rate = logging_rates.get(f"{phase}_rate", 60)
            now = time.time()
            if now - last_log >= rate:
                timestamp = current_iso8601()
                data = {
                    "boot": boot_id,
                    "uptime": get_uptime(),
                    "cpu_temp": get_cpu_temp(),
                    "wifi_rssi": get_wifi_rssi(),
                    "cpu_load": round(get_cpu_load(), 3),
                    "ram_usage": round(get_ram_usage(), 3),
                    "disk_usage": round(get_disk_usage(), 3),
                    "cpu_freq_mhz": get_cpu_freq()
                }
                for idx, addr in enumerate(INA260_ADDRESSES):
                    v, c = read_ina260(bus, addr)
                    data[f"ina{idx+1}_v"] = v
                    data[f"ina{idx+1}_i"] = c
                log_line(timestamp, data, bus)
                if wifi_connected():
                    upload_log(data)
                last_log = now
            time.sleep(1)

# === Helper for Buildingg Control Dicts ===
def build_camera_controls(cfg, mode="stills"):
    iso = cfg.get("iso", 0)
    autofocus = cfg.get("af_mode", cfg.get("autofocus", True))
    lens_position = cfg.get("lens_position", 0.0)

    controls = {
        "AeEnable": cfg.get("ae_enable", True),
        "AeExposureMode": EXPOSURE_MODES.get(cfg.get("ae_exposure_mode", "normal"), 0),
        "AeMeteringMode": METERING_MODES.get(cfg.get("ae_metering_mode", "centre"), 0),
        "AwbMode": AWB_MODES.get(cfg.get("awb_mode", "auto"), 0),
        "NoiseReductionMode": NR_MODES.get(cfg.get("noise_reduction_mode", "off"), 0),
        "Brightness": cfg.get("brightness", 0.0),
        "Contrast": cfg.get("contrast", 1.0),
        "Saturation": cfg.get("saturation", 1.0),
        "Sharpness": cfg.get("sharpness", 1.0),
        "ExposureValue": cfg.get("exposure_value", 0.0),
        "AfMode": 1 if autofocus else 0
    }

    if not autofocus:
        controls["LensPosition"] = float(lens_position)

    if mode == "stills":
        shutter = cfg.get("shutter", 0)
        if shutter > 0:
            controls["ExposureTime"] = int(shutter)
        if iso > 0:
            controls["AnalogueGain"] = float(iso) / 100

    return controls

# === Helper for Building Image Settig Dicts ===
def build_camera_controls(cfg, mode="stills"):
    iso = cfg.get("iso", 0)
    autofocus = cfg.get("af_mode", cfg.get("autofocus", True))
    lens_position = cfg.get("lens_position", 0.0)

    controls = {
        "AeExposureMode": EXPOSURE_MODES.get(cfg.get("ae_exposure_mode", "normal"), 0),
        "AeMeteringMode": METERING_MODES.get(cfg.get("ae_metering_mode", "centre"), 0),
        "AwbMode": AWB_MODES.get(cfg.get("awb_mode", "auto"), 0),
        "NoiseReductionMode": NR_MODES.get(cfg.get("noise_reduction_mode", "off"), 0),
        "Brightness": cfg.get("brightness", 0.0),
        "Contrast": cfg.get("contrast", 1.0),
        "Saturation": cfg.get("saturation", 1.0),
        "Sharpness": cfg.get("sharpness", 1.0),
        "ExposureValue": cfg.get("exposure_value", 0.0),
        "AfMode": 1 if autofocus else 0
    }

    if not autofocus:
        controls["LensPosition"] = float(lens_position)

    if mode == "stills":
        shutter = cfg.get("shutter", 0)
        if shutter > 0:
            controls["ExposureTime"] = int(shutter)
        if iso > 0:
            controls["AnalogueGain"] = float(iso) / 100
    elif mode == "video":
        controls["AeEnable"] = cfg.get("ae_enable", True)

    return controls


# === Apply Still Settings ===
def apply_still_settings(picam2, resolution, cfg):
    raw_enabled = cfg.get("raw", False)
    controls = build_camera_controls(cfg, mode="stills")
    return picam2.create_still_configuration(
        main={"size": resolution, "format": "BGR888"},
        raw={} if raw_enabled else None,
        controls=controls
    )

# === Apply Video Settings ===
def apply_video_settings(picam2, resolution, cfg):
    controls = build_camera_controls(cfg, mode="video")
    return picam2.create_video_configuration(
        main={"size": resolution},
        controls=controls
    )

# === Camera 0 Handler (Stills Only) ===
def cam0_handler_loop():
    picam2 = Picamera2(0)
    last_shot = 0
    still_res = tuple(still_cfg.get("resolution", [2304, 1296]))

    # Apply static config once
    still_config = apply_still_settings(picam2, still_res, still_cfg)
    picam2.configure(still_config)

    while True:
        phase = get_current_phase()
        now = time.time()

        if phase in ("ground", "los", "countdown", "flight"):
            interval = {"ground": 300, "los": 30, "countdown": 30, "flight": 10}[phase]
            if now - last_shot >= interval:
                ts = int(now)
                filename_jpg = get_unique_filename(os.path.join(cam0_dir, f"cam0_{ts}.jpg"))
                filename_dng = os.path.join(cam0_dir, f"cam0_{ts}.dng")

                try:
                    picam2.start()
                    time.sleep(1)

                    autofocus = cfg.get("af_mode", cfg.get("autofocus", True))
                    lens_position = cfg.get("lens_position", 0.0)

                    if not autofocus:
                        controls["LensPosition"] = float(lens_position)
                    
                    time.sleep(1)

                    req = picam2.switch_mode_capture_request_and_stop(still_config)
                    req.save("main", filename_jpg)

                    if still_cfg.get("raw", False):
                        req.save_dng(filename_dng)

                    print(f"cam0 still captured: {filename_jpg}")

                    rssi = get_wifi_rssi()
                    good_wifi = False
                    
                    try:
                        if rssi > -70:
                            good_wifi = True
                        else:
                            print(f"Wifi signal too weak for image upload. RSSI: {rssi}")
                    except Exception as e:
                        print("RSSI reading failed")
                        
                    if wifi_connected() and good_wifi:
                        cam_phase = get_current_phase()
                        remote_path = f"boot_{boot_id}/cam0/{cam_phase}/{os.path.basename(filename_jpg)}"
                        upload_image(filename_jpg, remote_path)

                    last_shot = now
                except Exception as e:
                    print(f"[cam0] Capture failed: {e}")

        time.sleep(1)


def cam1_handler_loop():
    stream_cfg = config.get("stream", {})
    still_cfg = config.get("stills", {})

    stream_res = tuple(stream_cfg.get("resolution", [1920, 1080]))
    ip = stream_cfg.get("target_ip", "192.168.1.100")
    port = stream_cfg.get("port", 5000)
    quality = stream_cfg.get("quality", "MEDIUM").upper()
    frame_skip = stream_cfg.get("frame_skip_count", 1)
    repeat = stream_cfg.get("repeat", True)

    still_res = tuple(still_cfg.get("resolution", [2304, 1296]))

    current_mode = None
    was_streaming = False
    last_shot = 0
    picam2 = Picamera2(1)

    while True:
        phase = get_current_phase()
        wifi = wifi_connected()
        now = time.time()

        if phase in ("countdown", "flight") and wifi:
            if current_mode != "stream":
                print(f"cam1 switching to stream mode: udp://{ip}:{port}")
                filename = os.path.join(cam1_dir, f"cam1_stream_{int(now)}.h264")
                try:
                    video_config = apply_video_settings(picam2, stream_res, config.get("video", {}))
                    picam2.configure(video_config)
                    encoder = H264Encoder(repeat=repeat)
                    output1 = FfmpegOutput(f"-f mpegts udp://{ip}:{port}")
                    output2 = FileOutput()
                    encoder.output = [output1, output2]
                    picam2.start_encoder(encoder)
                    picam2.start()
                    output2.fileoutput = filename
                    output2.start()
                    print(f"cam1 streaming started to udp://{ip}:{port} and saving to {filename}")
                    current_mode = "stream"

                    while current_mode == "stream" and get_current_phase() in ("countdown", "flight") and wifi_connected():
                        time.sleep(1)

                finally:
                    if output2:
                        output2.stop()
                    if picam2:
                        picam2.stop()
                    print("cam1 streaming stopped and file closed.")
                    current_mode = None

        elif phase in ("ground", "los"):
            interval = {"ground": 300, "los": 30}.get(phase)
            if current_mode != "still":
                still_config = apply_still_settings(picam2, still_res, still_cfg)
                picam2.configure(still_config)
                current_mode = "still"

            if now - last_shot >= interval:
                ts = int(now)
                filename_jpg = get_unique_filename(os.path.join(cam1_dir, f"cam1_{ts}.jpg"))
                filename_dng = os.path.join(cam1_dir, f"cam1_{ts}.dng")

                try:
                    picam2.start()
                    time.sleep(1)
                    autofocus = cfg.get("af_mode", cfg.get("autofocus", True))
                    lens_position = cfg.get("lens_position", 0.0)

                    if not autofocus:
                        controls["LensPosition"] = float(lens_position)
                    
                    time.sleep(1)
                    req = picam2.switch_mode_capture_request_and_stop(still_config)
                    req.save("main", filename_jpg)

                    if still_cfg.get("raw", False):
                        req.save_dng(filename_dng)
                    print(f"cam1 still captured: {filename_jpg}")
                    
                    
                    rssi = get_wifi_rssi()
                    good_wifi = False
                    
                    try:
                        if rssi > -70:
                            good_wifi = True
                        else:
                            print(f"Wifi signal too weak for image upload. RSSI: {rssi}")
                    except Exception as e:
                        print("RSSI reading failed")
                        
                    if wifi_connected() and good_wifi:
                        cam_phase = get_current_phase()
                        remote_path = f"boot_{boot_id}/cam1/{cam_phase}/{os.path.basename(filename_jpg)}"
                        upload_image(filename_jpg, remote_path)
                    
                    last_shot = now
                except Exception as e:
                    print(f"[cam1] Capture failed: {e}")

        time.sleep(1)


# === Main ===
if __name__ == "__main__":
    print(f"Boot {boot_id:03} initialized. Logging to: {log_file}")
    if sim_cfg.get("enabled", False):
        print("Simulation mode enabled")
    threading.Thread(target=logging_loop, daemon=True).start()
    threading.Thread(target=cam0_handler_loop, daemon=True).start()
    threading.Thread(target=cam1_handler_loop, daemon=True).start()
    while True:
        time.sleep(10)
