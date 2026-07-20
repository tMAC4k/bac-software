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

    @ Addressable MCU nodes on the CSP bus. Values are CSP node addresses;
    @ compile-time checked against bac/node_ids.h in CspBridge.cpp.
    enum McuNode: U8 {
        MCU1 = 2
        MCU2 = 3
        EPS = 4
    } default EPS

    @ MCU telecommand identifiers carried in bac_cmd_msg.cmd_id. Values are
    @ enum bac_cmd_id; compile-time checked in CspBridge.cpp.
    enum McuCmdId: U8 {
        NOP = 0
        SET_RAIL = 1
        SET_CHARGER = 2
        SET_LSW_DIAG = 3
        ENTER_SAFE = 4
        EXIT_SAFE = 5
        REBOOT = 6
    } default NOP

    @ MCU readable configuration parameters carried in bac_param_req. Values
    @ are enum bac_param_id; compile-time checked in CspBridge.cpp. (FPP
    @ identifiers cannot start with a digit, so rail names are suffixed.)
    enum McuParamId: U16 {
        RAIL_MON_MS = 0x10
        RAIL_RETRIES = 0x11
        PGOOD_TO_MS = 0x12
        HK_PUB_MS = 0x13
        UV_3V3_MV = 0x20
        OV_3V3_MV = 0x21
        OC_3V3_MA = 0x22
        UV_5V_MV = 0x23
        OV_5V_MV = 0x24
        OC_5V_MA = 0x25
        BAT_UV_MV = 0x26
        BAT_OV_MV = 0x27
        OT_MC = 0x28
    } default RAIL_MON_MS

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

        @ Send a telecommand to an MCU node (bac_cmd_msg on BAC_PORT_CMD) and
        @ wait for its bac_cmd_resp acknowledgement on the same connection.
        @ arg0/arg1 fill payload[0]/payload[1] (e.g. rail id and on/off for
        @ SET_RAIL); unused for parameterless commands.
        async command SEND_MCU_CMD(
            node: McuNode @< Target MCU node
            cmdId: McuCmdId @< Telecommand to execute
            arg0: U8 @< First payload byte
            arg1: U8 @< Second payload byte
        )

        @ Send the SBC clock to an MCU node as a bac_time_msg on BAC_PORT_TIME
        @ (fire and forget; the MCU rejects epochs below the shared validity
        @ floor, and the SBC skips sending while its own clock is below it).
        @ Alive nodes are also synced automatically every TIME_SYNC_INTERVAL_S.
        async command SET_MCU_TIME(
            node: McuNode @< Target MCU node
        )

        @ Send a SYNC trigger to an MCU node on BAC_PORT_SYNC; the node
        @ answers with a fresh time-aligned housekeeping snapshot on the
        @ housekeeping port.
        async command SEND_MCU_SYNC(
            node: McuNode @< Target MCU node
        )

        @ Read back one MCU configuration parameter (bac_param_req on
        @ BAC_PORT_PARAM); the value arrives in the MCU_PARAM_VALUE event.
        async command READ_MCU_PARAM(
            node: McuNode @< Target MCU node
            paramId: McuParamId @< Parameter to read
        )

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

        @ Bitmask of MCU nodes currently alive (bit n = CSP node n has a
        @ heartbeat within the timeout window).
        telemetry aliveNodes: U8 \
            format "0x{x}"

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
            node: McuNode
        ) \
            severity warning high \
            format "CspBridge: lost contact with node {}"

        @ MCU node heartbeat resumed after a NODE_LOST condition.
        event NODE_RECOVERED(
            node: McuNode
        ) \
            severity activity high \
            format "CspBridge: node {} heartbeat recovered"

        @ MCU node acknowledged a telecommand.
        event MCU_CMD_ACK(
            node: McuNode,
            cmdId: McuCmdId,
            seq: U16,
            status: I8
        ) \
            severity activity high \
            format "MCU node {}: cmd {} seq {} acked with status {}"

        @ No valid acknowledgement from the MCU node within the CSP timeout.
        event MCU_CMD_NO_REPLY(
            node: McuNode,
            cmdId: McuCmdId,
            seq: U16
        ) \
            severity warning high \
            format "MCU node {}: no valid ack for cmd {} seq {}"

        @ SBC clock sent to an MCU node.
        event MCU_TIME_SENT(
            node: McuNode,
            epoch: U32
        ) \
            severity activity low \
            format "MCU node {}: time set to epoch {}"

        @ Time distribution skipped: the SBC clock itself is below the shared
        @ validity floor (not yet NTP/GNSS-disciplined).
        event MCU_TIME_SKIPPED(
            epoch: U32
        ) \
            severity warning low \
            format "time sync skipped: SBC clock epoch {} below validity floor" \
            throttle 5

        @ SYNC trigger sent to an MCU node.
        event MCU_SYNC_SENT(
            node: McuNode
        ) \
            severity activity low \
            format "MCU node {}: SYNC trigger sent"

        @ MCU parameter read back successfully.
        event MCU_PARAM_VALUE(
            node: McuNode,
            paramId: McuParamId,
            value: I32
        ) \
            severity activity high \
            format "MCU node {}: param {} = {}"

        @ MCU refused the parameter read (unknown id or malformed request).
        event MCU_PARAM_READ_FAIL(
            node: McuNode,
            paramId: McuParamId,
            status: I8
        ) \
            severity warning high \
            format "MCU node {}: param {} read failed with status {}"

        @ No valid parameter reply from the MCU node within the CSP timeout.
        event MCU_PARAM_NO_REPLY(
            node: McuNode,
            paramId: McuParamId
        ) \
            severity warning high \
            format "MCU node {}: no valid reply for param {}"

        # ------------------------------------------------------------------
        # Ports
        # ------------------------------------------------------------------

        @ Scheduler input
        sync input port schedIn: Svc.Sched

        @ Health ping input
        async input port pingIn: Svc.Ping

        @ Health ping output
        output port pingOut: Svc.Ping

        @ One-way CSP send, served by the Roci.CspInterface driver.
        output port cspSend: Roci.CspSend

        @ Round-trip CSP transaction, served by the Roci.CspInterface driver.
        output port cspTransact: Roci.CspTransact

        @ Received CSP packets delivered by the driver. Guarded (not async):
        @ decode runs on the driver's receive task and the payload is only
        @ valid for the duration of the call.
        guarded input port cspRecv: Roci.CspRecv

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
