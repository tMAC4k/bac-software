// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — CspBridge Component Header
//
// Bridges CSP traffic between the CAN bus (MCU nodes) and the F Prime
// component framework.  Uses libcsp with SocketCAN backend.

#ifndef BAC_SBC_CSP_BRIDGE_HPP
#define BAC_SBC_CSP_BRIDGE_HPP

#include "BacSbc/Components/CspBridge/CspBridgeComponentAc.hpp"

extern "C" {
#include <bac/csp_ports.h>
#include <bac/node_ids.h>
#include <bac/msg_defs.h>
}

namespace BacSbc {

class CspBridge final : public CspBridgeComponentBase {
  public:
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
    // Internal state
    // ------------------------------------------------------------------

    U32 m_rxCount;      ///< Packets received from CSP
    U32 m_txCount;      ///< Packets sent to CSP
    U32 m_errCount;     ///< Cumulative error counter
    U8  m_lastRxNode;   ///< CSP node of last received packet

    // ------------------------------------------------------------------
    // CSP child task (blocks on csp_accept)
    // ------------------------------------------------------------------

    // TODO: Add Os::Task member for CSP RX child task
    // TODO: Add csp_socket_t* and csp_conn_t* members
};

}  // namespace BacSbc

#endif  // BAC_SBC_CSP_BRIDGE_HPP
