# Adapted form LightLoRa by Mark Zachmann (2018, MIT license) 
# https://github.com/MZachmann/LightLora_MicroPython

import time, struct
from machine import Pin, SPI
import math

class LoRa:
    def __init__(self, RST_Pin, CS1_Pin, CS2_Pin, SPI_CH, SCK_Pin, MOSI_Pin, MISO_Pin, DIO0_Pin, plus20dBm=False, config=None):
        self.pins = {
            'RST': RST_Pin,
            'CS1': CS1_Pin,
            'CS2': CS2_Pin,
            'SCK': SCK_Pin,
            'MOSI': MOSI_Pin,
            'MISO': MISO_Pin,
            'DIO0': DIO0_Pin
        }
        self.spi_channel = SPI_CH
        self.plus20dBm = plus20dBm

        # Allow config override
        self.user_config = config if config else {}

        self.ready = False
        self._init_radio()

    def _init_radio(self):
        rst_pin = Pin(self.pins['RST'], Pin.OUT)
        self.cs1_pin = Pin(self.pins['CS1'], Pin.OUT)
        self.cs2_pin = Pin(self.pins['CS2'], Pin.OUT)

        self._assert_mux()
        rst_pin.off()
        time.sleep(0.01)
        rst_pin.on()
        time.sleep(0.01)

        self.spi = SPI(self.spi_channel, baudrate=1_000_000, polarity=0, phase=0,
                       sck=Pin(self.pins['SCK']), mosi=Pin(self.pins['MOSI']), miso=Pin(self.pins['MISO']))

        self.RegTable = {
            'RegFifo': 0x00,
            'RegOpMode': 0x01,
            'RegFrfMsb': 0x06,
            'RegFrfMid': 0x07,
            'RegFrfLsb': 0x08,
            'RegPaConfig': 0x09,
            'RegFifoTxBaseAddr': 0x0e,
            'RegFifoRxBaseAddr': 0x0f,
            'RegFifoAddrPtr': 0x0d,
            'RegIrqFlags': 0x12,
            'RegRxNbBytes': 0x13,
            'RegPktSnrValue': 0x19,
            'RegPktRssiValue': 0x1a,
            'RegRssiValue': 0x1b,
            'RegModemConfig1': 0x1d,
            'RegModemConfig2': 0x1e,
            'RegPreambleMsb': 0x20,
            'RegPreambleLsb': 0x21,
            'RegPayloadLength': 0x22,
            'RegModemConfig3': 0x26,
            'RegSyncWord': 0x39,
            'RegInvertIQ': 0x33,
            'RegInvertIQ2': 0x3B,
            'RegDioMapping1': 0x40,
            'RegVersion': 0x42,
            'RegPaDac': 0x4d
        }

        self.Mode = {'SLEEP': 0b000, 'STANDBY': 0b001, 'TX': 0b011, 'RXCONTINUOUS': 0b101}

        version = self.read('RegVersion')
        print("SX1276 RegVersion:", hex(version))

        expected_mode = self.Mode['SLEEP'] | (1 << 7)
        self.write('RegOpMode', expected_mode)
        actual_mode = self.read('RegOpMode')
        if actual_mode != expected_mode:
            print("Error: RegOpMode mismatch")
            print("Expected:", hex(expected_mode), "Got:", hex(actual_mode))
            raise AssertionError("LoRa initialization failed")

        self.bandwidth = self.user_config.get("bandwidth", 125000)
        self.coding_rate = self.user_config.get("coding_rate", 1)  # 4/5
        self.spreading_factor = self.user_config.get("spreading_factor", 12)
        self.FRF_freq = self.user_config.get("frequency", 868.0)
        self.tx_power_dbm = self.user_config.get("tx_power_dbm", 14)
        self.preamble_length = self.user_config.get("preamble_length", 8)
        self.header_enabled = self.user_config.get("header_enabled", 0)
        self.low_data_rate_optimize = self.user_config.get("low_data_rate_optimize", 1)
        self.crc_enabled = self.user_config.get("crc_enabled", 1)
        self.plus20dBm = self.user_config.get("plus20dBm", False)


        bw_bits = {7800: 0b0000, 10400: 0b0001, 15600: 0b0010, 20800: 0b0011,
                   31250: 0b0100, 41700: 0b0101, 62500: 0b0110, 125000: 0b0111,
                   250000: 0b1000, 500000: 0b1001}.get(self.bandwidth, 0b0111)

        # RegModemConfig1: BW | CR | Explicit header (bit 0 = 0)
        self.write('RegModemConfig1', (bw_bits << 4) | (self.coding_rate << 1) | (1 if self.header_enabled else 0))

        # RegModemConfig2: SF | TX continuous=0 | CRC enabled (bit 2 = 1)
        self.write('RegModemConfig2', ((self.spreading_factor & 0xF) << 4) | (0 << 3) | (self.crc_enabled << 2))

        # RegModemConfig3: LowDataRateOptimize + AGC auto on
        self.write('RegModemConfig3', (self.low_data_rate_optimize << 3) | (1 << 2))

        # Sync Word (default LoRa public network value is 0x12)
        self.write('RegSyncWord', 0x12)

        # Disable IQ inversion (Normal mode)
        self.write('RegInvertIQ', 0x27)
        self.write('RegInvertIQ2', 0x1D)

        self.write('RegPreambleMsb', (self.preamble_length >> 8) & 0xFF)
        self.write('RegPreambleLsb', self.preamble_length & 0xFF)

        FXOSC = 32e6
        FSTEP = FXOSC / (2**19)
        Frf = int(self.FRF_freq * 1e6 / FSTEP)
        self.write('RegFrfMsb', (Frf >> 16) & 0xff)
        self.write('RegFrfMid', (Frf >> 8) & 0xff)
        self.write('RegFrfLsb', Frf & 0xff)

        self.write('RegPaConfig', (1 << 7) | (0x7 << 4) | (self.tx_power_dbm & 0x0F))

        if self.plus20dBm:
            self.tx_power_dbm = 20
            self.write('RegPaDac', 0x07)

        self.Fifo_Bottom = 0x00
        self.write('RegFifoTxBaseAddr', self.Fifo_Bottom)
        self.write('RegFifoRxBaseAddr', self.Fifo_Bottom)

        self.write('RegDioMapping1', 0b01 << 6)
        self.write('RegOpMode', self.Mode['STANDBY'] | (1 << 7))

        self.DIO0 = Pin(self.pins['DIO0'], Pin.IN)
        self.DIO0.irq(handler=self._irq_handler, trigger=Pin.IRQ_RISING)

        print("SX1276 initialized successfully.")
        self.ready = True

    def _assert_mux(self):
        self.cs1_pin.value(1)
        self.cs2_pin.value(0)

    def _deassert_mux(self):
        self.cs1_pin.value(0)
        self.cs2_pin.value(1)

    def write(self, reg, data):
        self._assert_mux()
        reg_addr = self.RegTable[reg] | 0x80
        if isinstance(data, int):
            data_bytes = bytes([reg_addr, data])
        elif isinstance(data, str):
            data_bytes = bytes([reg_addr]) + bytes(data, 'utf-8')
        elif isinstance(data, bytes):
            data_bytes = bytes([reg_addr]) + data
        else:
            raise TypeError("Unsupported data type for SPI write")

        # Only print FIFO writes
        if self.RegTable[reg] == self.RegTable['RegFifo']:
            print("Writing to FIFO:", data_bytes.hex())

        self.spi.write(data_bytes)
        self._deassert_mux()


    def read(self, reg=None, length=1):
        self._assert_mux()
        if length == 1:
            data = self.spi.read(length + 1, self.RegTable[reg])[1]
        else:
            data = self.spi.read(length + 1, self.RegTable[reg])[1:]
        self._deassert_mux()
        return data

    def _irq_handler(self, pin):
        print("IRQ triggered")
        flags = self.read('RegIrqFlags')
        print("IRQFlags:", hex(flags))
        self.write('RegIrqFlags', flags)  # Clear IRQ flags

    def estimate_airtime(self, payload_length, config=None):
        if config:
            SF = config.get("spreading_factor", self.spreading_factor)
            BW = config.get("bandwidth", self.bandwidth)
            CR = config.get("coding_rate", self.coding_rate)
            preamble_len = config.get("preamble_length", self.preamble_length)
            H = config.get("header_enabled", 0)  # 0 = explicit header
            DE = config.get("low_data_rate_optimize", 1)
            CRC = config.get("crc_enabled", 1)
        else:
            SF = self.spreading_factor
            BW = self.bandwidth
            CR = self.coding_rate
            preamble_len = self.preamble_length
            H = getattr(self, "header_enabled", 0)
            DE = getattr(self, "low_data_rate_optimize", 1)
            CRC = getattr(self, "crc_enabled", 1)

        PL = payload_length

        tsym = (2 ** SF) / BW
        tpreamble = (preamble_len + 4.25) * tsym

        payload_symb_nb = 8 + max(
            math.ceil(
                ((8 * PL - 4 * SF + 28 + 16 * CRC - 20 * H) /
                 (4 * (SF - 2 * DE)))
                * (CR + 4)
            ),
            0
        )

        tpayload = payload_symb_nb * tsym
        airtime = tpreamble + tpayload

        #print("Estimated airtime:", round(airtime * 1000, 2), "ms")
        return airtime
    
    def write_fifo(self, data):
        self._assert_mux()
        header = bytes([self.RegTable['RegFifo'] | 0x80])
        self.spi.write(header + data)
        self._deassert_mux()
    
    def send(self, data):
        if not self.ready:
            print("LoRa not ready.")
            return False

        self.write('RegIrqFlags', 0xFF)  # Clear old flags
        self.write('RegFifoAddrPtr', self.Fifo_Bottom)
        self.write_fifo(data)

        print("Payload length:", len(data))
        self.write('RegPayloadLength', len(data))
        self.write('RegOpMode', self.Mode['TX'])

        start = time.ticks_ms()
        timeout_ms = 3000  # 3 seconds

        while not self.DIO0.value():
            if time.ticks_diff(time.ticks_ms(), start) > timeout_ms:
                print("LoRa TX timeout.")
                self.write('RegOpMode', self.Mode['STANDBY'])  # Try to recover
                return False

        self.write('RegOpMode', self.Mode['STANDBY'])
        print("Packet sent.")
        self.estimate_airtime(len(data))
        return True


