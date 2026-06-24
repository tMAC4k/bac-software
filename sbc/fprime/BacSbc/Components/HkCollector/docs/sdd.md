# BacSbc::HkCollector

Housekeeping collector. Periodically reads the carrier sensors over I2C and
publishes them as F Prime telemetry: INA260 power monitors (main and aux rails)
and the BNO086 IMU rotation vector (quaternion) over SHTP / SH-2.

## Hardware notes

### BNO086 IMU (rotation vector)

The v1r1 carrier wires the BNO086 on I2C address 0x4A. The SH-2 protocol uses
I2C clock stretching, which the Raspberry Pi RP1 I2C controller is known to
mishandle, so IMU read reliability is a hardware-validation item on the real
carrier (tracked in #86 / #88). The component is therefore tolerant of IMU read
failures: it enables the rotation-vector stream once (retried until it takes),
then drains the latest report each cycle, and a failed IMU read does not fail
the overall housekeeping cycle.

The CM5 dev board exposes no `/dev/i2c-1`, so the IMU path cannot be exercised
there; it is validated only on the real carrier.

The BNO086 SH-2 firmware exposes no ambient-temperature report alongside the
rotation vector, so the `imuTemp` channel is left reserved (unchanged). See #86.

## Port Descriptions
| Name | Description |
|---|---|
| schedIn | Rate-group tick that drives the read/publish cycle |
| i2cWrite / i2cRead | I2C transactions to the INA260s and the BNO086 |

## Telemetry
| Name | Description |
|---|---|
| mainVoltage / mainCurrent / mainPower | INA260 main-rail power monitor |
| auxVoltage / auxCurrent / auxPower | INA260 aux-rail power monitor |
| imuQuatW / imuQuatX / imuQuatY / imuQuatZ | BNO086 rotation vector (Q14) |

## Change Log
| Date | Description |
|---|---|
| 2026-06 | Add BNO086 rotation vector over SHTP; document IMU hardware caveats |
