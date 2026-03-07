// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — CspBridge Component Header
//
// Bridges CSP traffic between the CAN bus (MCU nodes) and the F Prime
// component framework.  Uses libcsp with SocketCAN backend.

#ifndef BAC_SBC_CSP_BRIDGE_HPP
#define BAC_SBC_CSP_BRIDGE_HPP

#include "BacSbc/Components/CspBridge/CspBridgeComponentAc.hpp"
#include <Os/Task.hpp>

extern "C" {
#include <bac/csp_ports.h>
#include <bac/node_ids.h>
#include <bac/msg_defs.h>
}

namespace BacSbc {

class CspBridge final : public CspBridgeComponentBase {
  public:
    /// Maximum number of CSP nodes tracked for heartbeat monitoring.
    static constexpr U32 MAX_NODES = 32;

    /// Heartbeat timeout — if no heartbeat for this many seconds, node is lost.
    static constexpr U32 HEARTBEAT_TIMEOUT_S = 5;

    /// CSP RX accept/read timeout in milliseconds.
    static constexpr U32 CSP_RX_TIMEOUT_MS = 1000;

    /// CSP socket listen backlog.
    static constexpr U32 CSP_CONN_BACKLOG = 10;

    /// Construct CspBridge component.
    /// @param compName  component instance name
    CspBridge(const char* compName);

    /// Destroy CspBridge component.
    ~CspBridge();

    /// Initialize libcsp and open the SocketCAN interface.
    /// Called after component construction and port connection.
    /// @param canInterface  SocketCAN interface name (e.g. "can0")
    void initCsp(const char* canInterface);

  private:
    // ------------------------------------------------------------------
    // Command handlers (generated base class dispatches to these)
    // ------------------------------------------------------------------

    /// Handle NOOP command.
    void NOOP_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;

    /// Handle RESET_COUNTERS command.
    void RESET_COUNTERS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;

    // ------------------------------------------------------------------
    // Port handlers
    // ------------------------------------------------------------------

    /// Handle schedule input — emit telemetry channels.
    void schedIn_handler(FwIndexType portNum, U32 context) override;

    /// Handle health ping — echo key back to prove liveness.
    void pingIn_handler(FwIndexType portNum, U32 key) override;

    // ------------------------------------------------------------------
    // CSP RX child task
    // ------------------------------------------------------------------

    /// Static entry point for Os::Task.
    static void rxTaskEntry(void* ptr);

    /// RX loop — blocks on csp_accept(), routes packets by port.
    void rxTaskLoop();

    // ------------------------------------------------------------------
    // Packet handlers (called from rxTaskLoop)
    // ------------------------------------------------------------------

    /// Route a received CSP packet by destination port.
    void handleCspPacket(U8 srcNode, U8 dstPort, const U8* data, U32 size);

    /// Process heartbeat message from an MCU node.
    void handleHeartbeat(U8 srcNode, const U8* data, U32 size);

    /// Process housekeeping packet from an MCU node.
    void handleHkPacket(U8 srcNode, const U8* data, U32 size);

    /// Process FDIR alert from an MCU node.
    void handleFdirAlert(U8 srcNode, const U8* data, U32 size);

    /// Process power alert from EPS node.
    void handlePowerAlert(U8 srcNode, const U8* data, U32 size);

    // ------------------------------------------------------------------
    // TX path
    // ------------------------------------------------------------------

    /// Send a CSP packet to a destination node/port.
    /// @return true on success, false on failure
    bool sendCspPacket(U8 dstNode, U8 dstPort, const U8* data, U32 size);

    // ------------------------------------------------------------------
    // Internal state
    // ------------------------------------------------------------------

    U32 m_rxCount;          ///< Packets received from CSP
    U32 m_txCount;          ///< Packets sent to CSP
    U32 m_errCount;         ///< Cumulative error counter
    U8  m_lastRxNode;       ///< CSP node of last received packet

    Os::Task m_rxTask;      ///< RX child task handle
    bool m_running;         ///< RX task run flag
    bool m_cspInitialized;  ///< libcsp init success flag

    /// Last heartbeat uptime per node (0 = never seen).
    /// Used for FDIR — detect node loss when heartbeats stop.
    U32 m_lastHeartbeatSeq[MAX_NODES];
};

}  // namespace BacSbc

#endif  // BAC_SBC_CSP_BRIDGE_HPP
