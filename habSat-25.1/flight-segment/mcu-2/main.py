# GPS Logger for Build a CubeSat MCU Carrier v1r1 with Notecard in Function Slot 1
# Adapted from the Notecard MicroPython example at:
# https://github.com/blues/note-python (MIT License)

import sys
import time
from machine import UART, Pin, I2C
import notecard
from logger import LogManager
from framlogger import FRAMLogger
import DS3231
import env  # <-- Contains PRODUCT_UID

# Config
BOARDNAME = "MCU2"
LOG_INTERVAL = 30  # seconds
LED_PIN = 25  # on-board LED
led = Pin(LED_PIN, Pin.OUT)

# Initialize logger
logger = LogManager(BOARDNAME)

# Initialize Notecard via UART
port = UART(0, tx=Pin(0), rx=Pin(1), baudrate=9600)
card = notecard.OpenSerial(port, debug=True)

# Try to initialize FRAM for redundant logging (assuming SPI1 with MUX on CS)
framlogger = None
#try:
#    framlogger = FRAMLogger(
#        spi_id=1,
#        cs_pin=9,
#        mux_en_pin=13,
#        mux_cs2_pin=15
#    )
#    print("FRAM initialized successfully.") #TODO this gives false positives
#except Exception as e:
#    print("Unable to initialize FRAM:", e)

# Try to initialize I2C for RTC (assuming I2C0 with SCL=5, SDA=4)
rtc = None
try:
    i2c = I2C(0, scl=Pin(5), sda=Pin(4), freq=400_000)
    rtc = DS3231.DS3231(i2c)
    print("RTC initialized successfully.")
except Exception as e:
    print("Unable to initialize the RTC:", e)

# Initialize Notecard
def configure_notecard_if_needed(card, expected_uid):
    rsp = card.Transaction({"req": "hub.get"})
    current_uid = rsp.get("product")
    if current_uid != expected_uid:
        print(f"Configuring Notecard (was: {current_uid})...")
        card.Transaction({
            "req": "hub.set",
            "product": expected_uid,
            "mode": "continuous"
        })
    else:
        print(f"Notecard already configured with product: {current_uid}")

def configure_gps(card):
    card.Transaction({
        "req": "card.location.mode",
        "mode": "periodic",
        "seconds": 60
    })
    card.Transaction({
        "req": "card.location.track",
        "start": True,
        "heartbeat": True,
        "hours": 1
    })

def get_current_time():
    rsp = card.Transaction({"req": "card.location"})
    ts = rsp.get("time")
    if ts:
        return ts, "gps"
    try:
        if rtc:
            return rtc.get_unix_time(), "ds3231"
    except:
        pass
    rsp = card.Transaction({"req": "card.time"})
    ts = rsp.get("time")
    if ts:
        return ts, "notecard"
    return 0, "unknown"

# Log boot time
ts, source = get_current_time()
logger.log_line(ts, {"boot_time_source": source})
print(f"Boot time: {ts} ({source})")

def run_monitor():
    print("Connecting to Notecard...")
    configure_notecard_if_needed(card, env.PRODUCT_UID)
    configure_gps(card)

    while True:
        # Get temperature
        temp = None
        try:
            rsp = card.Transaction({"req": "card.temp"})
            temp = rsp.get("value")
        except:
            pass

        # Get location
        location = {
            "lat": None, "lon": None, "alt": None,
            "hdop": None, "satellites": None,
            "velocity": None, "heading": None,
            "location_source": "unknown",
            "status": None
        }

        try:
            rsp = card.Transaction({"req": "card.location"})
            location.update({
                "lat": rsp.get("lat"),
                "lon": rsp.get("lon"),
                "alt": rsp.get("alt"),
                "motion": body.get("motion"),
                "hdop": rsp.get("hdop"),
                "satellites": rsp.get("satellites"),
                "velocity": rsp.get("velocity"),
                "heading": rsp.get("heading"),
                "status": rsp.get("status"),
                "location_source": rsp.get("req") or "gps"
            })
            
            # Sync RTC from GPS if we have a fix and RTC is ready
            if location["lat"] is not None and rtc:
                try:
                    gps_ts = rsp.get("time")
                    if gps_ts:
                        gps_tuple = time.gmtime(gps_ts)
                        rtc.set_time(gps_tuple)
                        print("Synced RTC from GPS:", gps_tuple)
                except Exception as e:
                    print("Failed to sync RTC from GPS:", e)
        except:
            pass

        # LED blink for fix indicator
        if location["lat"] is not None:
            led.on()
            time.sleep(0.25)
            led.off()
        else:
            led.off()

        # Print and log
        print("---- GPS Status ----")
        print("Fix Source:", location["location_source"])
        print("Status:    ", location["status"])
        print("Satellites:", location["satellites"])
        print("HDOP:      ", location["hdop"])
        print("Lat/Lon:   ", location["lat"], location["lon"])
        print("Altitude:  ", location["alt"])
        print("--------------------\n")

        now_ts, _ = get_current_time()
        data = {
            "temp": temp,
            "battery": None
        }
        data.update(location)
        logger.log_line(now_ts, data)
        if framlogger:
            framlogger.log_line(now_ts, data)

        led.on()
        time.sleep(0.1)
        led.off()
        print(f"Sleeping for {LOG_INTERVAL}s")
        time.sleep(LOG_INTERVAL-0.1)


run_monitor()



