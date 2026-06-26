module BacSbc {

    @ Decoded MCU housekeeping (one telemetry sample, reported per node on its
    @ own channel). Mirrors the wire struct bac_mcu_hk_pkt fields that matter to
    @ ground; GNSS/IMU live in dedicated components, not here.
    struct NodeHk {
        @ Bus voltage
        vbus: U16 format "{} mV"
        @ Bus current (signed: reverse on charge)
        ibus: I16 format "{} mA"
        @ Bus power
        power: U16 format "{} mW"
        @ Board temperature
        mcuTemp: I16 format "{} mC"
        @ EPS rail enable + PGOOD bitfield (BAC_PWR_ST_*)
        railState: U8 format "0x{x}"
        @ Operating state (enum bac_node_state: 0 boot, 1 nominal, 2 safe, 3 error)
        nodeState: U8
        @ Uptime
        uptime: U32 format "{} s"
        @ RTC time (UNIX epoch; 0 until the clock is set)
        rtcEpoch: U32
        @ CAN frames transmitted
        canTx: U32
        @ CAN frames received
        canRx: U32
        @ CAN error counter
        canErr: U16
    }

    @ CSP-to-F-Prime bridge component.
    @ Runs a child task that blocks on csp_accept() for incoming CSP packets
    @ and translates them to F Prime port calls.  Outgoing commands are
    @ forwarded from F Prime ports to CSP destinations via libcsp.
    active component CspBridge {

        # ------------------------------------------------------------------
        # Commands
        # ------------------------------------------------------------------

        @ Reset all bridge counters to zero.
        async command RESET_COUNTERS

        # ------------------------------------------------------------------
        # Telemetry
        # ------------------------------------------------------------------

        @ Total CSP packets received from MCU nodes.
        telemetry rxCount: U32 \
            format "{} pkts"

        @ Total CSP packets sent to MCU nodes.
        telemetry txCount: U32 \
            format "{} pkts"

        @ Cumulative error count (parse errors, libcsp failures).
        telemetry errCount: U32

        @ CSP node address of the last received packet.
        telemetry lastRxNode: U8

        # --- MCU housekeeping, decoded from the 64-byte bac_mcu_hk_pkt on
        #     BAC_PORT_HK. One NodeHk channel per source node so each node's
        #     telemetry is unambiguous on the ground side. ---

        @ Decoded housekeeping from MCU-1 (CSP node 2).
        telemetry mcu1Hk: NodeHk

        @ Decoded housekeeping from MCU-2 (CSP node 3).
        telemetry mcu2Hk: NodeHk

        @ Decoded housekeeping from the EPS node (CSP node 4).
        telemetry epsHk: NodeHk

        # ------------------------------------------------------------------
        # Events
        # ------------------------------------------------------------------

        @ CSP interface initialized and listening on CAN bus.
        event CONNECTED \
            severity activity high \
            format "CspBridge: connected to CAN interface"

        @ CSP interface shut down or CAN bus lost.
        event DISCONNECTED \
            severity warning high \
            format "CspBridge: disconnected from CAN interface"

        @ CSP packet received from an MCU node.
        event PACKET_RX(
            srcNode: U8,
            srcPort: U8,
            len: U32
        ) \
            severity diagnostic \
            format "CspBridge: RX from node {} port {} ({} bytes)"

        @ CSP packet sent to an MCU node.
        event PACKET_TX(
            dstNode: U8,
            dstPort: U8,
            len: U32
        ) \
            severity diagnostic \
            format "CspBridge: TX to node {} port {} ({} bytes)"

        @ Error during CSP operation.
        event ERROR(
            msg: string size 80
        ) \
            severity warning high \
            format "CspBridge: error - {}"

        @ MCU node heartbeat lost - FDIR condition.
        event NODE_LOST(
            nodeAddr: U8
        ) \
            severity warning high \
            format "CspBridge: lost contact with node {}"

        # ------------------------------------------------------------------
        # Ports
        # ------------------------------------------------------------------

        @ Scheduler input
        sync input port schedIn: Svc.Sched

        @ Health ping input
        async input port pingIn: Svc.Ping

        @ Health ping output
        output port pingOut: Svc.Ping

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
