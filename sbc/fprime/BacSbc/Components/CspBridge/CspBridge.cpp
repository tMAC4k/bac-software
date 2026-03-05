// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — CspBridge Component Implementation
//
// This is a scaffold.  The full libcsp integration will be implemented
// once libcsp is available on the SBC Linux image (Yocto recipe) and
// the SocketCAN interface is validated on the CM5 carrier board.
//
// Architecture:
//   MCU nodes --CAN--> [SocketCAN] --> libcsp --> CspBridge --> F' ports
//   F' ports --> CspBridge --> libcsp --> [SocketCAN] --CAN--> MCU nodes

#include "CspBridge.hpp"
#include <Fw/Logger/Logger.hpp>

namespace BacSbc {

// ------------------------------------------------------------------
// Construction / destruction
// ------------------------------------------------------------------

CspBridge::CspBridge(const char* compName)
    : CspBridgeComponentBase(compName),
      m_rxCount(0),
      m_txCount(0),
      m_errCount(0),
      m_lastRxNode(0)
{
}

CspBridge::~CspBridge()
{
}

// ------------------------------------------------------------------
// Public methods
// ------------------------------------------------------------------

void CspBridge::initCsp(const char* canInterface)
{
    // TODO: Initialize libcsp once available.
    //
    //   csp_init();
    //   csp_can_socketcan_open_and_add_interface(canInterface, ...);
    //   csp_route_start_task(500, 0);
    //
    // Then spawn a child task to block on csp_accept():
    //   Os::Task::start(rxTaskEntry, ...);

    Fw::Logger::log("CspBridge: initialized (interface=%s, node=%d)\n",
                    canInterface, BAC_NODE_SBC);
    this->log_ACTIVITY_HI_CONNECTED();
}

// ------------------------------------------------------------------
// Command handlers
// ------------------------------------------------------------------

void CspBridge::NOOP_cmdHandler(
    FwOpcodeType opCode,
    U32 cmdSeq)
{
    Fw::Logger::log("CspBridge: NOOP received\n");
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void CspBridge::RESET_COUNTERS_cmdHandler(
    FwOpcodeType opCode,
    U32 cmdSeq)
{
    m_rxCount = 0;
    m_txCount = 0;
    m_errCount = 0;
    m_lastRxNode = 0;

    this->tlmWrite_rxCount(m_rxCount);
    this->tlmWrite_txCount(m_txCount);
    this->tlmWrite_errCount(m_errCount);
    this->tlmWrite_lastRxNode(m_lastRxNode);

    Fw::Logger::log("CspBridge: counters reset\n");
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace BacSbc
