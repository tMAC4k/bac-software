# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — HkCollector FPP Model
#
# Collects housekeeping telemetry from:
#   1. MCU heartbeats and HK packets (forwarded by CspBridge)
#   2. Local I2C sensors on the CM5 carrier board:
#      - INA260 x2 (main 5V rail + aux 3V3 rail)
#      - BNO086 IMU (orientation quaternion + temperature)
#
# Publishes consolidated HK telemetry for downlink.

module BacSbc {

    @ Housekeeping telemetry collector component.
    @ Reads local I2C sensors and consolidates with MCU data forwarded
    @ by CspBridge.  Scheduled by a rate group at 1 Hz.
    active component HkCollector {

        # ------------------------------------------------------------------
        # Commands
        # ------------------------------------------------------------------

        @ No-operation command — verifies command path is functional.
        async command NOOP \
            opcode 0x00

        @ Reset all HK counters to zero.
        async command RESET \
            opcode 0x01

        @ Force an immediate sensor poll (outside normal rate group).
        async command POLL_SENSORS \
            opcode 0x02

        # ------------------------------------------------------------------
        # Telemetry — power monitors (INA260 x2)
        # ------------------------------------------------------------------

        @ 5V_MAIN rail voltage in millivolts.
        telemetry mainVoltage: U16 \
            id 0 \
            format "{} mV"

        @ 5V_MAIN rail current in milliamps.
        telemetry mainCurrent: I16 \
            id 1 \
            format "{} mA"

        @ 5V_MAIN rail power in milliwatts.
        telemetry mainPower: U32 \
            id 2 \
            format "{} mW"

        @ 3V3_AUX rail voltage in millivolts.
        telemetry auxVoltage: U16 \
            id 3 \
            format "{} mV"

        @ 3V3_AUX rail current in milliamps.
        telemetry auxCurrent: I16 \
            id 4 \
            format "{} mA"

        @ 3V3_AUX rail power in milliwatts.
        telemetry auxPower: U32 \
            id 5 \
            format "{} mW"

        # ------------------------------------------------------------------
        # Telemetry — IMU (BNO086)
        # ------------------------------------------------------------------

        @ BNO086 quaternion W component (Q14 fixed-point).
        telemetry imuQuatW: I16 \
            id 6

        @ BNO086 quaternion X component (Q14 fixed-point).
        telemetry imuQuatX: I16 \
            id 7

        @ BNO086 quaternion Y component (Q14 fixed-point).
        telemetry imuQuatY: I16 \
            id 8

        @ BNO086 quaternion Z component (Q14 fixed-point).
        telemetry imuQuatZ: I16 \
            id 9

        @ BNO086 temperature in deci-Celsius.
        telemetry imuTemp: I16 \
            id 10 \
            format "{} dC"

        # ------------------------------------------------------------------
        # Telemetry — MCU status
        # ------------------------------------------------------------------

        @ Count of MCU heartbeats received since last reset.
        telemetry mcuHbCount: U32 \
            id 11

        # ------------------------------------------------------------------
        # Events
        # ------------------------------------------------------------------

        @ All sensors read successfully.
        event SENSOR_READ_OK \
            severity diagnostic \
            format "HkCollector: sensor read complete"

        @ A sensor read failed.
        event SENSOR_READ_FAIL(
            sensor: string size 32,
            errCode: I32
        ) \
            severity warning high \
            format "HkCollector: failed to read {} (err={})"

        @ Heartbeat received from an MCU node.
        event MCU_HEARTBEAT_RX(
            nodeId: U8
        ) \
            severity diagnostic \
            format "HkCollector: heartbeat from MCU node {}"

        # ------------------------------------------------------------------
        # Ports
        # ------------------------------------------------------------------

        @ Scheduler input — driven by a 1 Hz rate group.
        async input port schedIn: Svc.Sched

        @ Command receive port
        command recv port cmdIn

        @ Command registration port
        command reg port cmdRegOut

        @ Command response port
        command resp port cmdResponseOut

        @ Event output port
        event port eventOut

        @ Text event output port
        text event port textEventOut

        @ Telemetry output port
        telemetry port tlmOut

        @ Time get port
        time get port timeGetOut

        @ Health ping input
        async input port pingIn: Svc.Ping

        @ Health ping output
        output port pingOut: Svc.Ping

    }

}
