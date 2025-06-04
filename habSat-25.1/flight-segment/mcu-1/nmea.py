class NMEAParser:
    def parse(self, line):
        if not line.startswith('$'):
            return None
        fields = line.strip().split(',')
        try:
            if fields[0].endswith('GGA') and len(fields) >= 10:
                return self._parse_gga(fields)
            elif fields[0].endswith('RMC') and len(fields) >= 10:
                return self._parse_rmc(fields)
        except:
            return None
        return None

    def _parse_gga(self, f):
        return {
            'type': 'GGA',
            'time': f[1],
            'lat': self._coord(f[2], f[3]),
            'lon': self._coord(f[4], f[5]),
            'fix': int(f[6]) if f[6].isdigit() else 0,
            'alt': float(f[9]) if f[9] else None,
        }

    def _parse_rmc(self, f):
        knots = float(f[7]) if f[7] else 0.0
        ts = self._nmea_timestamp(f[1], f[9])
        return {
            'type': 'RMC',
            'timestamp': ts,
            'lat': self._coord(f[3], f[4]),
            'lon': self._coord(f[5], f[6]),
            'speed_mps': knots * 0.514444,
        }

    def _coord(self, value, direction):
        if not value:
            return None
        deg = int(value[:2]) if len(value) > 4 else 0
        min = float(value[2:])
        coord = deg + min / 60.0
        return -coord if direction in ('S', 'W') else coord

    def _nmea_timestamp(self, t_str, d_str):
        import utime
        try:
            hh = int(t_str[0:2])
            mm = int(t_str[2:4])
            ss = int(float(t_str[4:]))
            dd = int(d_str[0:2])
            mo = int(d_str[2:4])
            yy = int(d_str[4:6]) + 2000
            return utime.mktime((yy, mo, dd, hh, mm, ss, 0, 0))
        except:
            return None
