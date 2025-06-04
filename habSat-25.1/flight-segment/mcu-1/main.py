# GPS Logger with LoRa for Build a CubeSat MCU Carrier v1r1
# UART GPS + LoRa CBOR telemetry, RTC + FRAM + logging

import sys
import math
import utime as time
import cbor
from machine import UART, Pin, I2C
from SX1276_Tx_3 import LoRa
from logger import LogManager
from framlogger import FRAMLogger
import DS3231
from nmea import NMEAParser

# Config
BOARDNAME = "MCU1"
LOG_INTERVAL = 10  # seconds
MAX_LORA_PAYLOAD_LEN = 4 # bytes # should be 50 when 3 byte bug is solved
LED_PIN = 25
led = Pin(LED_PIN, Pin.OUT)
led.off()


# Init logger
logger = LogManager(BOARDNAME)

# Init GPS NMEA parser
parser = NMEAParser()

# Init FRAM - conflict with UART1, not time to fix
framlogger = None
#try:
#    framlogger = FRAMLogger(
#        spi_id=1,
#        cs_pin=9,
#        mux_en_pin=13,
#        mux_cs2_pin=15
#    )
#    print("FRAM initialized successfully.")
#except Exception as e:
#    print("Unable to initialize FRAM:", e)

# Init RTC
rtc = None
try:
    i2c = I2C(0, scl=Pin(5), sda=Pin(4), freq=400_000)
    rtc = DS3231.DS3231(i2c)
    print("RTC initialized successfully.")
except Exception as e:
    print("Unable to initialize the RTC:", e)

# Init GPS UART
gps = None
try:
    gps = UART(1, tx=Pin(8), rx=Pin(9), baudrate=38400)
except Exception as e:
    print("Unable to initialize GPS via UART:", e)

# Init LoRa
lora_config = {
    "frequency": 868.0,
    "bandwidth": 125000,
    "spreading_factor": 12,
    "coding_rate": 1,              # 1: 4/5, 2: 4/6, 3: 4/7, 4: 4/8
    "crc_enabled": 1,              # 1 = enabled, 0 = disabled
    "preamble_length": 8,
    "header_enabled": 0,           # 0 = explicit, 1 = implicit
    "tx_power_dbm": 14,
    "low_data_rate_optimize": 1,   # 1 = enabled
    "plus20dBm": False             # True to enable PA boost mode
}

lora = None
try:
    lora = LoRa(
        RST_Pin=17,
        CS1_Pin=21,
        CS2_Pin=11,
        SPI_CH=0,
        SCK_Pin=22,
        MOSI_Pin=23,
        MISO_Pin=20,
        DIO0_Pin=6,
        config=lora_config
    )
except Exception as e:
    print("Unable to initialize LoRa:", e)
    lora = None

# Time fallback
def get_current_time(gps_ts=None):
    if gps_ts:
        return gps_ts, "gps"
    try:
        if rtc:
            return rtc.get_unix_time(), "ds3231"
    except:
        pass
    return 0, "unknown"

# Main loop
def main():
    ts, source = get_current_time()
    logger.log_line(ts, {"boot_time_source": source})
    print(f"Boot time: {ts} ({source})")

    log_counter = 0
    lora_last_sent = -1
    lora_wait_intervals = 9999  # fallback if LoRa failed to init

    if lora:
        try:
            airtime = lora.estimate_airtime(MAX_LORA_PAYLOAD_LEN, config=lora_config)
            lora_wait_intervals = math.ceil((airtime / 0.01 / LOG_INTERVAL) * 1.1)
        except Exception as e:
            print("LoRa airtime estimation failed:", e)

    while True:
        gga_data = None
        rmc_data = None
        start = time.ticks_ms()

        while time.ticks_diff(time.ticks_ms(), start) < 5000:
            if gps and gps.any():
                try:
                    line = gps.readline()
                    if line:
                        decoded = line.decode('ascii').strip()
                        parsed = parser.parse(decoded)
                        if parsed:
                            if parsed['type'] == 'GGA':
                                gga_data = parsed
                            elif parsed['type'] == 'RMC':
                                rmc_data = parsed
                except:
                    pass
            time.sleep_ms(100)

        if gga_data and gga_data.get('fix', 0) > 0:
            telemetry = {
                'la': round(gga_data['lat'], 4),
                'lo': round(gga_data['lon'], 4),
                'al': int(gga_data['alt']) if gga_data['alt'] else None,
            }
            
            # temporary until lora 3 byte bug is solved, only sending 4 bytes of altitude
            #----
            compressed_alt = None
            if gga_data['alt'] is not None:
                try:
                    compressed_alt = int(float(gga_data['alt']) * 0.1)
                except:
                    pass
            #----
                
            if rmc_data:
                telemetry['sp'] = round(rmc_data.get('speed_mps', 0.0), 1)
                telemetry['ts'], source = get_current_time(rmc_data.get('timestamp'))
            else:
                telemetry['ts'], source = get_current_time()

            logger.log_line(telemetry['ts'], telemetry)
            if framlogger:
                framlogger.log_line(telemetry['ts'], telemetry)

            led.on()
            time.sleep(0.25)
            led.off()

            if lora and compressed_alt and (log_counter - lora_last_sent) >= lora_wait_intervals:
                try:
                    #binary = cbor.dumps(telemetry)
                    binary = cbor.dumps(compressed_alt)
                    lora.send(binary)
                    print("LoRa telemetry sent.")
                    lora_last_sent = log_counter
                    airtime = lora.estimate_airtime(len(binary), config=lora_config)
                    lora_wait_intervals = math.ceil((airtime / 0.01 / LOG_INTERVAL) * 1.1)
                    txlog = {
                        "tx_bytes": len(binary),
                        "tx_airtime_ms": round(airtime * 1000, 2),
                        "tx_wait_intervals": lora_wait_intervals
                    }
                    logger.log_line(telemetry['ts'], txlog)
                    if framlogger:
                        framlogger.log_line(telemetry['ts'], txlog)
                    print(f"{telemetry['ts']} TX Info:", txlog)
                    led.on()
                    time.sleep(0.25)
                    led.off()
                except Exception as e:
                    print("LoRa send failed:", e)
        else:
            print("No GPS fix")

        log_counter += 1
        time_until_lora = max((lora_wait_intervals - (log_counter - lora_last_sent)) * LOG_INTERVAL, 0)
        print(f"Sleeping for {LOG_INTERVAL}s – {time_until_lora + LOG_INTERVAL}s until next LoRa TX attempt\n")

        time.sleep(LOG_INTERVAL)

main()

