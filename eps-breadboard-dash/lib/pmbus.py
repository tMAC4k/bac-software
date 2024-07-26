"""
`pmbus.py`
====================================================

Build a CubeSat MicroPython helper functions for communicating with a PMBus device.
This is just a stub and needs a bunch of work to be production ready.

* Author: Manuel Imboden
"""

# TODO implement handshaking, datasheet p. 61, currently untested and set to Falses
# TODO implement common features like status check, en/dis write protect
# TODO we would implement alert monitoring in the main program, right?
# TODO what do we need to change to read WORDS?

# Command code for PAGE selection
PAGE_COMMAND = 0x00

# Exponent for LIN16 conversion
LIN16_EXP = (
    -4
)  # HACK Should be -12 per data sheet, but -4 seems to give correct results?


# Functions for converting PMBus specific formats
def linear_16u_to_float(linear_value, exponent=LIN16_EXP):
    # The exponent is fixed for Linear_16u format
    float_value = linear_value * (2**exponent)
    return float_value


def linear_5s_11s_to_float(linear_value):
    # Extract exponent and mantissa
    exponent = (linear_value >> 11) & 0x1F
    mantissa = linear_value & 0x7FF

    # Adjust for negative values if exponent is signed
    if exponent >= 0x10:  # 5-bit signed integer range is -16 to 15
        exponent -= 0x20

    # Adjust for negative values if mantissa is signed
    if mantissa >= 0x400:  # 11-bit signed integer range is -1024 to 1023
        mantissa -= 0x800

    # Calculate the float value
    float_value = mantissa * (2**exponent)
    return float_value


# HACK TODO This is terrible
def linear_5s_11s_to_float_STUPID(linear_value):
    """WARNING: This is e super stupid implementation for L5_11 based on an excel spread sheet.
    I was unable to get the real implementation to work with actual numbers from my LTM4675 and
    I ran out of time before shooting the video. So i hacked this together. This will need to go away QUICK
    """

    def flip_bits(binary_string):
        flipped_string = "".join("1" if bit == "0" else "0" for bit in binary_string)
        return flipped_string

    def bin2dec(binary_string):
        # Determine the length of the binary string
        n = len(binary_string)

        # Convert binary string to integer
        value = int(binary_string, 2)

        # Check if the binary number is negative (if the first bit is 1)
        if binary_string[0] == "1":
            # Calculate the signed value
            value -= 2**n

        return value

    # hex_byte_1 = hex(value)[-2:]
    bin_byte_1 = bin(linear_value)[2:]
    exp_sign = bin_byte_1[0]
    three_bits = bin_byte_1[-3:]
    sign = 1 if three_bits[0] == "0" else -1
    exponent = bin2dec("".join([exp_sign * 5, bin_byte_1[0:5]]))
    mantissa = three_bits[-2:] + bin_byte_1
    some_step = hex(int(three_bits[-2:], 2))[2:] + hex(linear_value)[-2:]
    result = sign * int(some_step, 16) * (2 ** int(exponent))

    return result


# Format conversion lookup
format_conversion_map = {
    "lin11-float": linear_5s_11s_to_float_STUPID,
    "lin16-float": linear_16u_to_float,
}


# Main
def wait_for_device_ready(address, max_tries=10):
    MFR_COMMON_REGISTER = 0xEF
    HANDSHAKE_READY_BITS = 0x68
    tries = 0

    while tries < max_tries:
        # Read the MFR_COMMON register
        mfr_common_value = read_pmbus_register(address, MFR_COMMON_REGISTER, length=1)
        if mfr_common_value is not None:
            # Check if bits 6, 5, and 4 are set
            if (mfr_common_value & HANDSHAKE_READY_BITS) == HANDSHAKE_READY_BITS:
                return True
        sleep(0.1)  # Add a small delay to prevent busy-waiting
        tries += 1

    print(f"Device 0x{address:02X} not ready after {max_tries} tries")
    return False


def read_register(
    i2c, address, register, length=2, page=None, handshake=False, conversion=None
):
    try:
        if handshake and not wait_for_device_ready(address):
            return

        if page is not None:
            # If a page is specified, select the page first
            i2c.writeto(address, bytes([PAGE_COMMAND, page]), False)
            # print(f"Page {page} selected for device 0x{address:02X}")

        # Send the command to read the specified PMBus register
        i2c.writeto(address, bytes([register]), False)

        # Read 'length' bytes of data from the device with repeated start
        data = i2c.readfrom(address, length)

        # Convert the data to an integer value (16-bit or 8-bit based on length)
        if length == 2:
            value = (data[0] << 8) | data[1]
        else:
            value = data[0]

        # HACK only the last 2 bytes are significant, TODO figure out why that is
        value = value & 0xFF

        # Apply conversion if specified
        if conversion is not None:
            conversion += "-float"
            conversion_function = format_conversion_map.get(conversion)
            value = conversion_function(value)

        return value
    except Exception as e:
        print(
            f"Error reading PMBus command 0x{register:02X} from device 0x{address:02X}: {e}"
        )
        return None


def write_register(
    i2c, address, register, data, page=None, handshake=True, conversion=None
):
    try:
        if handshake and not wait_for_device_ready(address):
            return

        if page is not None:
            # If a page is specified, select the page first
            i2c.writeto(address, bytes([PAGE_COMMAND, page]))
            # print(f"Page {page} selected for device 0x{address:02X}")

        # Handle 8-bit and 16-bit data
        if data > 0xFF:
            # Data is 16-bit, split into two bytes
            data_bytes = bytes([register, (data >> 8) & 0xFF, data & 0xFF])
        else:
            # Data is 8-bit
            data_bytes = bytes([register, data])

        # Send the register address followed by the data bytes to the specified I2C address
        i2c.writeto(address, data_bytes)
        print(
            f"Data 0x{data:04X} written to register 0x{register:02X} of device 0x{address:02X}"
        )
    except Exception as e:
        print(
            f"Error writing data 0x{data:04X} to register 0x{register:02X} of device 0x{address:02X}: {e}"
        )
