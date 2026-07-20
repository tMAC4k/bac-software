// ======================================================================
// \title  CspBridge.hpp
// \author nate
// \brief  hpp file for CspBridge component implementation class
// ======================================================================

#ifndef BacSbc_CspBridge_HPP
#define BacSbc_CspBridge_HPP

#include <atomic>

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

    //! Automatic time-sync interval for alive nodes, in schedIn ticks (1 Hz).
    static constexpr U32 TIME_SYNC_INTERVAL_S = 600;

    //! Construct CspBridge object
    CspBridge(const char* const compName  //!< The component name
    );

    //! Destroy CspBridge component.
    ~CspBridge();

    // ------------------------------------------------------------------
    // Pure wire-format helpers (no I/O; unit-testable byte-for-byte
    // against the shared bac/msg_defs.h layouts)
    // ------------------------------------------------------------------

    //! Fill a bac_cmd_msg for an MCU telecommand.
    static void buildCmdMsg(struct bac_cmd_msg& msg,
                            U8 cmdId,
                            U8 targetNode,
                            U16 seq,
                            U8 arg0,
                            U8 arg1);

    //! Validate and decode a bac_cmd_resp reply.
    //! Checks length and that cmd_id/seq echo the request.
    //! @return true if the reply is valid; status is set on success
    static bool parseCmdResp(const U8* data, I32 size, U8 expectCmdId, U16 expectSeq, I8& status);

    //! Fill a bac_time_msg (source = ground) from an epoch + microseconds.
    //! @return false if the epoch is below the shared validity floor
    static bool buildTimeMsg(struct bac_time_msg& msg, U32 epochSeconds, U32 microseconds);

    //! Validate and decode a bac_param_resp reply. A reply is accepted when
    //! it echoes the requested id, or when it reports a negative status (the
    //! MCU echoes id 0 for a malformed request).
    //! @return true if the reply is valid; status and value are set on success
    static bool parseParamResp(const U8* data, I32 size, U16 expectParamId, I8& status, I32& value);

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

    //! Handler implementation for cspRecv
    //!
    //! Received CSP packets delivered by the Roci.CspInterface driver.
    void cspRecv_handler(FwIndexType portNum,  //!< The port number
                         U8 node,
                         U8 cspPort,
                         Fw::Buffer& payload) override;

    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command RESET_COUNTERS
    //!
    //! Reset all bridge counters to zero.
    void RESET_COUNTERS_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                   U32 cmdSeq            //!< The command sequence number
                                   ) override;

    //! Handler implementation for command SEND_MCU_CMD
    //!
    //! Send a telecommand to an MCU node and wait for its acknowledgement.
    void SEND_MCU_CMD_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                 U32 cmdSeq,           //!< The command sequence number
                                 BacSbc::McuNode node,
                                 BacSbc::McuCmdId cmdId,
                                 U8 arg0,
                                 U8 arg1) override;

    //! Handler implementation for command SET_MCU_TIME
    //!
    //! Send the SBC clock to an MCU node.
    void SET_MCU_TIME_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                 U32 cmdSeq,           //!< The command sequence number
                                 BacSbc::McuNode node) override;

    //! Handler implementation for command SEND_MCU_SYNC
    //!
    //! Send a SYNC trigger to an MCU node.
    void SEND_MCU_SYNC_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                  U32 cmdSeq,           //!< The command sequence number
                                  BacSbc::McuNode node) override;

    //! Handler implementation for command READ_MCU_PARAM
    //!
    //! Read back one MCU configuration parameter.
    void READ_MCU_PARAM_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                   U32 cmdSeq,           //!< The command sequence number
                                   BacSbc::McuNode node,
                                   BacSbc::McuParamId param) override;

    // ------------------------------------------------------------------
    // Packet handlers (called from cspRecv_handler)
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
    // TX helpers (thin wrappers over the driver ports)
    // ------------------------------------------------------------------

    /// Send a one-way CSP packet (fire and forget) through the driver.
    /// @return true on success, false on failure
    bool sendCspPacket(U8 dstNode, U8 dstPort, const U8* data, U32 size);

    /// Round-trip CSP transaction through the driver.
    /// @return number of reply bytes copied into rx, or -1 on failure/timeout
    I32 transactCsp(U8 dstNode, U8 dstPort, const U8* tx, U32 txSize, U8* rx, U32 rxCap);

    //! Build and send the current SBC clock to a node (shared by the manual
    //! command and the automatic periodic sync).
    //! @return true if a valid time message was sent
    bool sendTimeToNode(U8 node);

    // ------------------------------------------------------------------
    // State
    // ------------------------------------------------------------------

    U32 m_rxCount;    //!< Packets received from CSP
    U32 m_txCount;    //!< Packets sent to CSP
    U32 m_errCount;   //!< Cumulative error counter
    U8 m_lastRxNode;  //!< CSP node of last received packet
    U16 m_cmdSeq;     //!< Monotonic bac_cmd_msg sequence number

    //! Last heartbeat uptime per node (0 = never seen).
    //! Used for FDIR - detect node loss when heartbeats stop.
    U32 m_lastHeartbeatSeq[MAX_NODES];

    // Heartbeat-loss detection. Heartbeats arrive on the driver's receive
    // task (through cspRecv) while the timeout scan runs on the rate-group
    // thread, so the shared fields are atomics. schedIn runs at 1 Hz, making
    // one tick approximately one second.

    //! Rate-group tick counter (starts at 1 so 0 can mean "never seen").
    std::atomic<U32> m_tick;

    //! Tick of the last heartbeat per node (0 = never seen).
    std::atomic<U32> m_lastHeartbeatTick[MAX_NODES];

    //! Latched lost state per node (NODE_LOST fired, awaiting recovery).
    std::atomic<bool> m_nodeLost[MAX_NODES];

    //! Tick of the last automatic time sync per node (0 = never synced).
    //! Only touched from the schedIn (rate group) thread.
    U32 m_lastTimeSyncTick[MAX_NODES];
};

}  // namespace BacSbc

#endif  // BAC_SBC_CSP_BRIDGE_HPP
