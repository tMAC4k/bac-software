# habSat 25.1 Telemetry Notes
## Lora

LoRa will be on 868 MHz @ SF12, BW125, CR 4/5, 14 dBm (25 mW), 1% duty cycle (SRD Band / ETSI EN 300 220)

868.0–868.6 MHz → 1% duty cycle
869.4–869.65 MHz → 10% duty cycle (but often reserved or limited to 500 mW ERP and specific use)

That means: 1% duty cycle = 36 seconds per hour of airtime

SF	    Max Payload	        Time on Air (per byte)
12	    51 bytes	        ~16 ms/byte at 125 kHz
11	    ~51–102 bytes	    
10	    ~102–222 bytes

Realistic maximum ranges (for 868 MHz / BW125 / 14 dBm TX):
SF	Max Range (open air, LOS)
7	~2–5 km
8	~5–10 km
9	~10–20 km
10	~20–40 km
11	~30–60 km
12	50–100+ km

At SF12/BW125, a 40-byte CBOR payload typically takes ~1200 ms airtime (1.2 seconds)
TX very 2 minutes is safe, every 1 minute is borderline, every 30 seconds exceeds the 1% duty cycle

So we will TX every 2 minutes with alternating payloads using CBOR compression:

A. GNSS: lat deg, lon deg, alt m, speed m/s

4 decimals for lat and lon (bounding box of ~11×7.6 m) and omit the tens (so 49.12 -> 9.12)

gnss = {
    la: 0.0000,
    lo: 0.0000,
    al: 00000,
    sp: 00,
}

time stamp is not needed bc it will just be GPS time, which we can record as we receive the tx.

B. SYS: timestamp seconds, uptime seconds, z-spin rate deg/s, supply voltage (3v3, 5v) V, temp (ina260, bno086, rp2040) degC, bat load switch volt/curr/temp  

timestamp: only 5 right digits (ts_compact = ts % 100000  # e.g. 1716582820 → 82820) 0–99999 seconds, max 27.7 hours

sys = {
    t: 00000,
    ut: 0000,
    gz: 0.0,
    vs: [0.00, 0.00]
    tm: [-00.00, -00.00, -00.00]
    b: [0000, 00.00, -00.00]  
}
