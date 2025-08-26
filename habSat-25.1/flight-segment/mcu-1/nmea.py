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
        """Parse NMEA ddmm.mmmm (lat) or dddmm.mmmm (lon) without assuming degree width."""
        if not value:
            return None

        # Split integer/fractional parts
        if '.' in value:
            whole, frac = value.split('.', 1)
            minutes_str = whole[-2:] + '.' + frac   # last 2 digits are minutes, rest is degrees
        else:
            whole = value
            minutes_str = whole[-2:]                # no decimal (rare), minutes as integer

        deg_str = whole[:-2]
        if not deg_str or not minutes_str:
            return None

        deg = int(deg_str)
        minutes = float(minutes_str)
        coord = deg + minutes / 60.0

        if direction in ('S', 'W'):
            coord = -coord
        return coord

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
