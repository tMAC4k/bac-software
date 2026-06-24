module BacSbc {
    @ Housekeeping telemetry collector component.
    @ Reads local I2C sensors and consolidates with MCU data forwarded
    @ by CspBridge.  Scheduled by a rate group at 1 Hz.
    active component HkCollector {

        # ------------------------------------------------------------------
        # Commands
        # ------------------------------------------------------------------

        @ Reset all HK counters to zero.
        async command RESET

        @ Force an immediate sensor poll (outside normal rate group).
        async command POLL_SENSORS

        # ------------------------------------------------------------------
        # Telemetry
        # ------------------------------------------------------------------

        @ 5V_MAIN rail voltage in millivolts.
        telemetry mainVoltage: U16 \
            format "{} mV"

        @ 5V_MAIN rail current in milliamps.
        telemetry mainCurrent: I16 \
            format "{} mA"

        @ 5V_MAIN rail power in milliwatts.
        telemetry mainPower: U32 \
            format "{} mW"

        @ 3V3_AUX rail voltage in millivolts.
        telemetry auxVoltage: U16 \
            format "{} mV"

        @ 3V3_AUX rail current in milliamps.
        telemetry auxCurrent: I16 \
            format "{} mA"

        @ 3V3_AUX rail power in milliwatts.
        telemetry auxPower: U32 \
            format "{} mW"

        @ BNO086 quaternion W component (Q14 fixed-point).
        telemetry imuQuatW: I16

        @ BNO086 quaternion X component (Q14 fixed-point).
        telemetry imuQuatX: I16

        @ BNO086 quaternion Y component (Q14 fixed-point).
        telemetry imuQuatY: I16

        @ BNO086 quaternion Z component (Q14 fixed-point).
        telemetry imuQuatZ: I16

        @ BNO086 temperature in deci-Celsius.
        telemetry imuTemp: I16 \
            format "{} dC"

        @ Count of MCU heartbeats received since last reset.
        telemetry mcuHbCount: U32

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

        @ Scheduler input
        sync input port schedIn: Svc.Sched

        @ Health ping input
        async input port pingIn: Svc.Ping

        @ Health ping output
        output port pingOut: Svc.Ping

        @ I2C write-then-read (repeated start) to the carrier sensors via the Linux
        @ I2C driver. Used for the INA260 register reads (write reg pointer, read 2 bytes).
        output port i2cWriteRead: Drv.I2cWriteRead

        @ I2C write to the BNO086 IMU via the Linux I2C driver. Used to send SHTP
        @ control packets (the SH-2 Set Feature command that enables rotation vector).
        output port i2cWrite: Drv.I2c

        @ I2C read from the BNO086 IMU via the Linux I2C driver. Used to pull SHTP
        @ input-report packets (the rotation-vector quaternion).
        output port i2cRead: Drv.I2c

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeGetOut

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

        @ Enables telemetry channels handling
        import Fw.Channel
    }
}
