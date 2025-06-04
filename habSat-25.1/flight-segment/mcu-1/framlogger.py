#WORK IN PROGRESS
from machine import SPI, Pin

# FRAM details
FRAM_SIZE = 32 * 1024          # 32KB total
FRAM_HEADER_SIZE = 4           # bytes for write pointer
FRAM_START_ADDR = FRAM_HEADER_SIZE

class FRAMLogger:
    def __init__(self, spi_id, cs_pin, mux_en_pin, mux_cs2_pin):
        self._mux_enable = Pin(mux_en_pin, Pin.OUT)
        self._cs2_select = Pin(mux_cs2_pin, Pin.OUT)
        self._mux_enable.value(0)  # LOW to enable mux
        self._cs2_select.value(1)  # HIGH to select FRAM

        self.cs = Pin(cs_pin, Pin.OUT)
        self.cs.value(1)
        self.spi = SPI(spi_id, baudrate=2_000_000, polarity=0, phase=0)

        # ✅ Check if FRAM is responsive
        self.cs.value(0)
        self.spi.write(bytearray([0x05]))  # Read Status Register
        status = self.spi.read(1)
        self.cs.value(1)

        if not status or status[0] == 0xFF:
            raise RuntimeError("FRAM not responding or invalid status register")

        self.write_ptr = self._read_write_pointer()

    def _fram_write(self, addr, data):
        self.cs.value(0)
        cmd = bytearray([0x02]) + addr.to_bytes(2, 'big')  # WRITE opcode
        self.spi.write(cmd + data)
        self.cs.value(1)

    def _fram_read(self, addr, length):
        self.cs.value(0)
        cmd = bytearray([0x03]) + addr.to_bytes(2, 'big')  # READ opcode
        self.spi.write(cmd)
        result = self.spi.read(length)
        self.cs.value(1)
        return result

    def _read_write_pointer(self):
        try:
            data = self._fram_read(0x0000, FRAM_HEADER_SIZE)
            return int.from_bytes(data, 'big')
        except:
            return FRAM_START_ADDR

    def _save_write_pointer(self):
        data = self.write_ptr.to_bytes(4, 'big')
        self._fram_write(0x0000, data)

    def write_line(self, line):
        if not isinstance(line, bytes):
            line = line.encode('utf-8')
        line += b'\n'
        if self.write_ptr + len(line) >= FRAM_SIZE:
            self.write_ptr = FRAM_START_ADDR  # wrap around
        self._fram_write(self.write_ptr, line)
        self.write_ptr += len(line)
        self._save_write_pointer()
    
    def log_line(self, timestamp, data):
        line = f"{timestamp}"
        for k, v in data.items():
            if v is not None:
                line += f", {k}={v}"
        self._write_line(line)

    def read_all(self):
        # Read from FRAM_START_ADDR to current pointer
        if self.write_ptr <= FRAM_START_ADDR:
            return []

        logs = []
        addr = FRAM_START_ADDR
        while addr < self.write_ptr:
            chunk_size = min(64, self.write_ptr - addr)
            chunk = self._fram_read(addr, chunk_size)
            try:
                end = chunk.index(b'\n')
                logs.append(chunk[:end].decode('utf-8'))
                addr += end + 1
            except ValueError:
                break  # no complete line
        return logs




