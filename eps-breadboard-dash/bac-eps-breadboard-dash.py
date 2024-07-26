# CC0 1.0 Universal (CC0 1.0) Public Domain Dedication
#
# By Manuel Imboden, 2024
#
# The person who associated a work with this deed has dedicated the work to
# the public domain by waiving all of his or her rights to the work worldwide
# under copyright law, including all related and neighboring rights, to the
# extent allowed by law.
#
# You can copy, modify, distribute and perform the work, even for commercial
# purposes, all without asking permission.
#
# Unless stated otherwise, the person who associated a work with this deed
# makes no warranties about the work, and disclaims liability for all uses
# of the work, to the fullest extent permitted by applicable law.
#
# When using or citing the work, you should not imply endorsement by the
# author or the affirmer.
#
# For more information, see https://creativecommons.org/publicdomain/zero/1.0/
"""
`bac-eps-breadboard-dash`
====================================================

MicroPython dashboard for monitoring sensor data. To be run on Raspberry Pi Pico.

* Author(s): Manuel Imboden
* License: CC0 1.0 Public Domain
"""

# TODO Loss of Signal (LOS) handling is not quite implemented, just defaults to 0
# Please note that everything related to PMBus barely works and only reading is usable.

import network
import ujson
import ubinascii
from time import sleep
from machine import I2C, ADC, Pin, Timer

import ina228
from pct2075 import pct2075
from microdot.microdot import Microdot, Response

from pmbus import read_register

from secrets.secrets import secrets

# Set up general constants
SSID = secrets["ssid"]
PASSWORD = secrets["pw"]
LOS = 0  # Value to send if no data is present
INA228_SHUNT = 0.015  # Ohms

# Set up I2C addresses and registers, according to datasheets
INA228_ADD = 64
LTM4675_ADD = 0x4F
# LTM4675_ADD_GLOBAL = 0x5A
# LTM4675_ADD_RAIL = 0x5B
LTM4675_REG_READ_VIN = 0x88
LTM4675_REG_READ_IIN = 0x89
LTM4675_REG_READ_VOUT = 0x8B
LTM4675_REG_READ_IOUT = 0x8C

# Set up pins
I2C0 = I2C(0, sda=Pin(0), scl=Pin(1))  # Adafruit Breakouts
I2C1 = I2C(1, sda=Pin(14), scl=Pin(15))  # Analog Devices LTM4675
GP16 = Pin(16, Pin.IN, Pin.PULL_DOWN)  # Charge status
ADC0 = ADC(0)  # Battery voltage through resistor divider
ADC4 = ADC(4)  # Pico internal temperature sensor
LED = Pin("LED", machine.Pin.OUT)  # Pico LED

# Initialize PCT2075 temperature sensor
temp_sensor = pct2075.PCT2075(I2C0)

# Initialize INA228 current sensor
current_sensor = ina228.INA228(I2C0, address=INA228_ADD, shunt_ohms=INA228_SHUNT)
current_sensor.reset_all()

# Blink fast to show initialization
for i in range(5):
    LED.toggle()
    sleep(0.1)


# Blink slow when running
def blink(timer):
    LED.toggle()


led_timer = Timer()
led_timer.init(freq=2, mode=Timer.PERIODIC, callback=blink)

# Main
try:

    # Connect to WIFI
    wlan = network.WLAN(network.STA_IF)
    wlan.active(True)
    wlan.connect(SSID, PASSWORD)

    max_wait = 10
    while max_wait > 0:
        if wlan.status() < 0 or wlan.status() >= 3:
            break
        max_wait -= 1
        print("waiting for connection...")
        sleep(1)

    if wlan.status() != 3:
        raise RuntimeError("network connection failed")
    else:
        print("connected")
        status = wlan.ifconfig()
        print("ip = " + status[0])

    # Load HTML
    with open("index.html", "r") as file:
        html = file.read()

    # Initialize the web server
    app = Microdot()
    Response.default_content_type = "text/html"

    @app.route("/")
    def index(request):
        return html

    @app.route("/data")
    def data(request):
        # Read LTM4675 through PMBus. LOS  value if falsy
        iout1 = (
            read_register(
                I2C1, LTM4675_ADD, LTM4675_REG_READ_IOUT, page=0x00, conversion="lin11"
            )
            or LOS
        )
        iout2 = (
            read_register(
                I2C1, LTM4675_ADD, LTM4675_REG_READ_IOUT, page=0x01, conversion="lin11"
            )
            or LOS
        )
        vout1 = (
            read_register(
                I2C1, LTM4675_ADD, LTM4675_REG_READ_VOUT, page=0x00, conversion="lin16"
            )
            or LOS
        )
        vout2 = (
            read_register(
                I2C1, LTM4675_ADD, LTM4675_REG_READ_VOUT, page=0x01, conversion="lin16"
            )
            or LOS
        )

        # Read INA228 current via I2C
        ibat = current_sensor.get_current() or LOS

        # Read VBAT through resistor divider
        vbat = ADC0.read_u16() * 3.3 / 65536 * 4.54

        # Read LTM8062 through GPIO 16
        charge = False if GP16.value() == 1 else True

        # Read temp form PCT2075 via I2C
        temp1 = temp_sensor.temperature or LOS

        # Read internal temp from rpi Pico, formula given in RP2040 Datasheet
        temp2 = 27 - (ADC4.read_u16() * 3.3 / 65535 - 0.706) / 0.001721

        # Read INA228 temp via I2C
        temp3 = current_sensor.get_temp_voltage() or LOS

        data = {
            "ibat": round(ibat * 1000),
            "iout1": round(iout1 * 1000),
            "iout2": round(iout2 * 1000),
            "vbat": round(vbat, 2),
            "vout1": round(vout1, 2),
            "vout2": round(vout2, 2),
            "temp1": round(temp1, 2),
            "temp2": round(temp2, 2),
            "temp3": round(temp3, 2),
            "charge": charge,
        }
        return ujson.dumps(data)

    app.run(host="0.0.0.0", port=80)

except Exception as e:
    print(e)

finally:
    led_timer.deinit()
    LED.off()
    print("\nExiting...\n")
