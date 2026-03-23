module BacSbc {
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
