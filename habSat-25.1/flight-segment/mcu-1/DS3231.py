import time

class DS3231:
    DS3231_ADDRESS = 0x68

    def __init__(self, i2c):
        self.i2c = i2c
        if DS3231.DS3231_ADDRESS not in i2c.scan():
            raise OSError("DS3231 not found on I2C bus")

    def _bcd_to_dec(self, bcd):
        return (bcd // 16) * 10 + (bcd % 16)
        
    def _dec_to_bcd(self, val):
        return (val // 10) << 4 | (val % 10)

    def get_unix_time(self):
        data = self.i2c.readfrom_mem(self.DS3231_ADDRESS, 0x00, 7)
        sec = self._bcd_to_dec(data[0] & 0x7F)
        min = self._bcd_to_dec(data[1])
        hour = self._bcd_to_dec(data[2])
        day = self._bcd_to_dec(data[4])
        month = self._bcd_to_dec(data[5] & 0x1F)
        year = self._bcd_to_dec(data[6]) + 2000

        return time.mktime((year, month, day, hour, min, sec, 0, 0))

    def set_time(self, datetime_tuple):
        year, month, day, hour, minute, second = datetime_tuple[:6]
        year -= 2000  # DS3231 stores year as offset from 2000

        data = bytearray(7)
        data[0] = self._dec_to_bcd(second)
        data[1] = self._dec_to_bcd(minute)
        data[2] = self._dec_to_bcd(hour)
        data[3] = 0  # Day of week (not used)
        data[4] = self._dec_to_bcd(day)
        data[5] = self._dec_to_bcd(month)
        data[6] = self._dec_to_bcd(year)

        self.i2c.writeto_mem(self.DS3231_ADDRESS, 0x00, data)



