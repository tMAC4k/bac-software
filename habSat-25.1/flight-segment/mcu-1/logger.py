import os
import time

DISK_USAGE_THRESHOLD = 0.10  # 10% free
LOG_DIR = "logs"

class LogManager:
    def __init__(self, boardname):
        self.boardname = boardname
        self.log_file = self._init_log_file()

    def _init_log_file(self):
        # Create logs dir if it doesn't exist
        try:
            os.mkdir(LOG_DIR)
        except OSError:
            pass  # already exists

        # Scan existing logs
        files = os.listdir(LOG_DIR)
        prefix = f"log_{self.boardname}_"
        max_num = 0
        matching_files = []

        for fname in files:
            if fname.startswith(prefix) and fname.endswith(".txt"):
                matching_files.append(fname)
                try:
                    num = int(fname[len(prefix):-4])
                    max_num = max(max_num, num)
                except ValueError:
                    continue

        # Check storage
        try:
            statvfs = os.statvfs("/")
            free_ratio = statvfs[3] / statvfs[2]  # f_bavail / f_blocks
        except:
            free_ratio = 1  # Assume OK if unsupported

        # Overwrite oldest if space low
        if free_ratio < DISK_USAGE_THRESHOLD and matching_files:
            fname = sorted(matching_files)[0]
        else:
            next_num = max_num + 1
            fname = f"{prefix}{'%04d' % next_num}.txt"

        return f"{LOG_DIR}/{fname}"

    def log_line(self, timestamp, data):
        line = f"{timestamp}"
        for k, v in data.items():
            if v is not None:
                line += f", {k}={v}"
        with open(self.log_file, "a") as f:
            f.write(line + "\n")
            os.sync()

    def _format_iso8601(self, ts):
        try:
            t = time.gmtime(ts)
            return "{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z".format(*t[0:6])
        except:
            return "1970-01-01T00:00:00Z"

