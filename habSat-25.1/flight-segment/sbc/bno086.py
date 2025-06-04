import time
from smbus2 import SMBus, i2c_msg

BNO086_ADDR = 0x4A
SHTP_HEADER_LEN = 4
SEQ_NUM = [0] * 6  # 6 channels

# Channel numbers
CHANNEL_EXECUTABLE = 1
CHANNEL_CONTROL = 2
CHANNEL_REPORTS = 3

def _send_packet(bus, channel, payload):
    global SEQ_NUM
    length = len(payload) + SHTP_HEADER_LEN
    packet = bytearray()
    packet += length.to_bytes(2, 'little')
    packet.append(channel)
    packet.append(SEQ_NUM[channel])
    SEQ_NUM[channel] = (SEQ_NUM[channel] + 1) % 256
    packet += payload
    write = i2c_msg.write(BNO086_ADDR, packet)
    bus.i2c_rdwr(write)

def _read_packet(bus):
    try:
        read = i2c_msg.read(BNO086_ADDR, 512)
        bus.i2c_rdwr(read)
        data = bytes(read)
        length = data[0] | (data[1] << 8)
        if length == 0:
            return None, None
        channel = data[2]
        return channel, data[SHTP_HEADER_LEN:length]
    except:
        return None, None

def init_bno086(bus):
    # No formal init needed if booted clean. Optionally you can reset or start specific sensors.
    # This example assumes it's already running with default sensor reports enabled.
    return True

def read_bno086(bus):
    channel, data = _read_packet(bus)
    if channel != CHANNEL_REPORTS or not data:
        return {}

    report_id = data[0]
    if report_id == 0x05:  # Rotation Vector
        qw, qx, qy, qz = [int.from_bytes(data[i:i+2], 'little', signed=True) / 16384.0 for i in range(2, 10, 2)]
        accuracy = data[10]
        return {
            'rot_w': qw, 'rot_x': qx, 'rot_y': qy, 'rot_z': qz,
            'rot_acc': accuracy
        }
    elif report_id == 0x07:  # Linear Acceleration
        ax, ay, az = [int.from_bytes(data[i:i+2], 'little', signed=True) / 100.0 for i in range(2, 8, 2)]
        return {
            'acc_x': ax, 'acc_y': ay, 'acc_z': az
        }
    elif report_id == 0x08:  # Gyroscope
        gx, gy, gz = [int.from_bytes(data[i:i+2], 'little', signed=True) / 16.0 for i in range(2, 8, 2)]
        return {
            'gyr_x': gx, 'gyr_y': gy, 'gyr_z': gz
        }
    elif report_id == 0x09:  # Magnetometer
        mx, my, mz = [int.from_bytes(data[i:i+2], 'little', signed=True) / 16.0 for i in range(2, 8, 2)]
        return {
            'mag_x': mx, 'mag_y': my, 'mag_z': mz
        }
    elif report_id == 0x06:  # Gravity
        gx, gy, gz = [int.from_bytes(data[i:i+2], 'little', signed=True) / 100.0 for i in range(2, 8, 2)]
        return {
            'grav_x': gx, 'grav_y': gy, 'grav_z': gz
        }

    return {}
