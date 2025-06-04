# boot.py
from machine import Pin
import time

print("Delaying boot for 5s – press reset to abort...")
time.sleep(5)

#DOESNT WORK 
#Use GPIO24 (SWDIO) as safe-mode trigger (expecting HIGH when test point pulled up)
#safe_pin = Pin(24, Pin.IN, Pin.PULL_DOWN)

#if safe_pin.value():
#    print("SAFE MODE: GPIO24 HIGH – skipping main.py")
#    led = Pin(25, Pin.OUT)

#    led.on()
#    time.sleep(0.5)
#    led.off()
    
#    raise SystemExit

#else:
#    try:
#        print("Running main.py")
#        import main  # this runs main.py
#    except Exception as e:
#        print("Error running main.py:", e)
    
