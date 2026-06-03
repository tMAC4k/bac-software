// ======================================================================
// \title  CspBridge.hpp
// \author nate
// \brief  hpp file for CspBridge component implementation class
// ======================================================================

#ifndef BacSbc_CspBridge_HPP
#define BacSbc_CspBridge_HPP

#include <Os/Task.hpp>
#include "BacSbc/Components/CspBridge/CspBridgeComponentAc.hpp"

extern "C" {
#include <bac/csp_ports.h>
#include <bac/msg_defs.h>
#include <bac/node_ids.h>
}

namespace BacSbc {

class CspBridge final : public CspBridgeComponentBase {
  public:
    //! Maximum number of CSP nodes tracked for heartbeat monitoring.
    static constexpr U32 MAX_NODES = 32;

    //! Heartbeat timeout — if no heartbeat for this many seconds, node is lost.
    static constexpr U32 HEARTBEAT_TIMEOUT_S = 5;

    //! CSP RX accept/read timeout in milliseconds.
    static constexpr U32 CSP_RX_TIMEOUT_MS = 1000;

    //! CSP socket listen backlog.
    static constexpr U32 CSP_CONN_BACKLOG = 10;

    //! Construct CamCapture object
    CspBridge(const char* const compName  //!< The component name
    );

    //! Destroy CspBridge component.
    ~CspBridge();

    //! Initialize libcsp and open the SocketCAN interface.
    //! Called after component construction and port connection.
    //! @param canInterface  SocketCAN interface name (e.g. "can0")
    void configure(const char* canInterface);

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for schedIn
    //!
    //! Scheduler input
    void schedIn_handler(FwIndexType portNum,  //!< The port number
                         U32 context           //!< The call order
                         ) override;

    //! Handler implementation for pingIn
    //!
    //! Health ping input
    void pingIn_handler(FwIndexType portNum,  //!< The port number
                        U32 key               //!< The key value
                        ) override;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command RESET_COUNTERS
    //!
    //! Reset all bridge counters to zero.
    void RESET_COUNTERS_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                   U32 cmdSeq            //!< The command sequence number
                                   ) override;

    // ------------------------------------------------------------------
    // CSP RX child task
    // ------------------------------------------------------------------

    /// Static entry point for Os::Task.
    static void rxTaskEntry(void* ptr);

    /// RX loop — blocks on csp_accept(), routes packets by port.
    void rxTaskLoop();

    /// Static entry point for the CSP router task.
    static void routerTaskEntry(void* ptr);

    /// Router loop — pumps csp_route_work() so frames reach sockets.
    void routerTaskLoop();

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
    // State
    // ------------------------------------------------------------------

    U32 m_rxCount;    //!< Packets received from CSP
    U32 m_txCount;    //!< Packets sent to CSP
    U32 m_errCount;   //!< Cumulative error counter
    U8 m_lastRxNode;  //!< CSP node of last received packet

    Os::Task m_rxTask;      //!< RX child task handle
    Os::Task m_routerTask;  //!< CSP router task handle (pumps csp_route_work)
    bool m_running;         //!< RX task run flag
    bool m_cspInitialized;  //!< libcsp init success flag

    //! Last heartbeat uptime per node (0 = never seen).
    //! Used for FDIR - detect node loss when heartbeats stop.
    U32 m_lastHeartbeatSeq[MAX_NODES];
};

}  // namespace BacSbc

#endif  // BAC_SBC_CSP_BRIDGE_HPP
