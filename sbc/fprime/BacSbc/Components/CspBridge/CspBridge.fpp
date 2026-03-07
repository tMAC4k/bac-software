# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — CspBridge FPP Model
#
# Bridges CubeSat Space Protocol (CSP) traffic between the CAN bus
# (MCU nodes) and the F Prime component framework.  Uses libcsp with
# SocketCAN backend (can0).
#
# Architecture:
#   MCU nodes --CAN--> SocketCAN --> libcsp --> CspBridge --> F' ports
#   F' ports --> CspBridge --> libcsp --> SocketCAN --CAN--> MCU nodes

module BacSbc {

    @ CSP-to-F-Prime bridge component.
    @ Runs a child task that blocks on csp_accept() for incoming CSP packets
    @ and translates them to F Prime port calls.  Outgoing commands are
    @ forwarded from F Prime ports to CSP destinations via libcsp.
    active component CspBridge {

        # ------------------------------------------------------------------
        # Commands
        # ------------------------------------------------------------------

        @ No-operation command — verifies command path is functional.
        async command NOOP \
            opcode 0x00

        @ Reset all bridge counters to zero.
        async command RESET_COUNTERS \
            opcode 0x01

        # ------------------------------------------------------------------
        # Telemetry
        # ------------------------------------------------------------------

        @ Total CSP packets received from MCU nodes.
        telemetry rxCount: U32 \
            id 0 \
            format "{} pkts"

        @ Total CSP packets sent to MCU nodes.
        telemetry txCount: U32 \
            id 1 \
            format "{} pkts"

        @ Cumulative error count (parse errors, libcsp failures).
        telemetry errCount: U32 \
            id 2

        @ CSP node address of the last received packet.
        telemetry lastRxNode: U8 \
            id 3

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
            format "CspBridge: error — {}"

        @ MCU node heartbeat lost — FDIR condition.
        event NODE_LOST(
            nodeAddr: U8
        ) \
            severity warning high \
            format "CspBridge: lost contact with node {}"

        # ------------------------------------------------------------------
        # Ports
        # ------------------------------------------------------------------

        @ Schedule input — driven by 1 Hz rate group for telemetry emission.
        async input port schedIn: Svc.Sched

        @ Command receive port
        command recv port cmdIn

        @ Command registration port
        command reg port cmdRegOut

        @ Command response port
        command resp port cmdResponseOut

        @ Event output port
        event port eventOut

        @ Text event output port (for logging)
        text event port textEventOut

        @ Telemetry output port
        telemetry port tlmOut

        @ Time get port (for timestamps)
        time get port timeGetOut

        @ Health ping input — responds to Health component liveness checks.
        async input port pingIn: Svc.Ping

        @ Health ping output — returns ping response.
        output port pingOut: Svc.Ping

    }

}
