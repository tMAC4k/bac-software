// ======================================================================
// \title  CspBridge.cpp
// \author nate
// \brief  cpp file for CspBridge component implementation class
// ======================================================================

#include "CspBridge.hpp"
#include <Fw/Logger/Logger.hpp>
#include <Fw/Types/String.hpp>

#ifdef BAC_HAS_LIBCSP
extern "C" {
#include <csp/csp.h>
#include <csp/drivers/can_socketcan.h>
#include <csp/interfaces/csp_if_can.h>
}
#endif

namespace BacSbc {

// ------------------------------------------------------------------
// Component construction and destruction
// ------------------------------------------------------------------

CspBridge ::CspBridge(const char* compName)
    : CspBridgeComponentBase(compName),
      m_rxCount(0),
      m_txCount(0),
      m_errCount(0),
      m_lastRxNode(0),
      m_rxTask(),
      m_routerTask(),
      m_running(false),
      m_cspInitialized(false) {
    std::memset(m_lastHeartbeatSeq, 0, sizeof(m_lastHeartbeatSeq));
}

CspBridge ::~CspBridge() {
    m_running = false;
}

void CspBridge ::configure(const char* canInterface) {
#ifdef BAC_HAS_LIBCSP
    // Initialize libcsp core
    csp_init();

    // Open SocketCAN interface (MCP251863 via mcp251xfd driver)
    int error = csp_can_socketcan_open_and_add_interface(canInterface, CSP_IF_CAN_DEFAULT_NAME, BAC_NODE_SBC,
                                                         500000,  // 500 kbps — matches MCU CAN configuration
                                                         true,    // promiscuous for bus monitoring
                                                         nullptr);
    if (error != CSP_ERR_NONE) {
        this->log_WARNING_HI_ERROR(Fw::String("Failed to open SocketCAN interface"));
        m_errCount++;
        return;
    }

    m_cspInitialized = true;

    // Set the run flag BEFORE starting the tasks: each task body loops on
    // `while (m_running)`, so a task that gets scheduled before this assignment
    // would otherwise see false and exit immediately.
    m_running = true;

    // Start CSP router task. libcsp v2 has no csp_route_start_task(); a task
    // must pump csp_route_work() so incoming frames are routed to sockets.
    Os::Task::Arguments routerArgs(Fw::String("CspRouter"), routerTaskEntry, this);
    const Os::Task::Status routerStatus = m_routerTask.start(routerArgs);

    // Spawn RX child task.
    Os::Task::Arguments args(Fw::String("CspBridgeRx"), rxTaskEntry, this);
    const Os::Task::Status rxStatus = m_rxTask.start(args);

    if (routerStatus != Os::Task::OP_OK || rxStatus != Os::Task::OP_OK) {
        // A worker failed to start. Clear the run flag so any task that did
        // start exits its loop, mark the bridge uninitialized so sendCspPacket()
        // refuses TX, and report. Never leave m_running asserted with no task
        // pumping the router/RX path.
        m_running = false;
        m_cspInitialized = false;
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("Failed to start CSP worker task(s)"));
        return;
    }

    Fw::Logger::log("CspBridge: initialized (interface=%s, node=%d)\n", canInterface, BAC_NODE_SBC);
    this->log_ACTIVITY_HI_CONNECTED();
#else
    (void)canInterface;
    Fw::Logger::log("CspBridge: libcsp not available - stub mode\n");
    this->log_ACTIVITY_HI_CONNECTED();
#endif
}

// ------------------------------------------------------------------
// CSP RX child task
// ------------------------------------------------------------------

void CspBridge ::rxTaskEntry(void* ptr) {
    FW_ASSERT(ptr != nullptr);
    static_cast<CspBridge*>(ptr)->rxTaskLoop();
}

void CspBridge ::rxTaskLoop() {
#ifdef BAC_HAS_LIBCSP
    csp_socket_t sock;
    csp_bind(&sock, CSP_ANY);
    csp_listen(&sock, CSP_CONN_BACKLOG);

    while (m_running) {
        csp_conn_t* conn = csp_accept(&sock, CSP_RX_TIMEOUT_MS);
        if (conn == nullptr) {
            continue;
        }

        csp_packet_t* packet = csp_read(conn, CSP_RX_TIMEOUT_MS);
        if (packet != nullptr) {
            const U8 srcNode = csp_conn_src(conn);
            const U8 dstPort = csp_conn_dport(conn);
            const U32 size = packet->length;

            m_rxCount++;
            m_lastRxNode = srcNode;

            this->log_DIAGNOSTIC_PACKET_RX(srcNode, dstPort, size);
            handleCspPacket(srcNode, dstPort, packet->data, size);

            csp_buffer_free(packet);
        }

        csp_close(conn);
    }
#endif
}

void CspBridge ::routerTaskEntry(void* ptr) {
    FW_ASSERT(ptr != nullptr);
    static_cast<CspBridge*>(ptr)->routerTaskLoop();
}

void CspBridge ::routerTaskLoop() {
#ifdef BAC_HAS_LIBCSP
    while (m_running) {
        (void)csp_route_work();
    }
#endif
}

// ------------------------------------------------------------------
// Packet routing
// ------------------------------------------------------------------

void CspBridge ::handleCspPacket(U8 srcNode, U8 dstPort, const U8* data, U32 size) {
    switch (dstPort) {
        case BAC_PORT_HEARTBEAT:
            handleHeartbeat(srcNode, data, size);
            break;
        case BAC_PORT_HK:
            handleHkPacket(srcNode, data, size);
            break;
        case BAC_PORT_FDIR:
            handleFdirAlert(srcNode, data, size);
            break;
        case BAC_PORT_PWR_ALERT:
            handlePowerAlert(srcNode, data, size);
            break;
        default:
            Fw::Logger::log("CspBridge: unhandled port %d from node %d\n", dstPort, srcNode);
            break;
    }
}

void CspBridge ::handleHeartbeat(U8 srcNode, const U8* data, U32 size) {
    if (size < sizeof(struct bac_heartbeat_msg)) {
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("Heartbeat packet too short"));
        return;
    }

    const auto* hb = reinterpret_cast<const struct bac_heartbeat_msg*>(data);

    if (srcNode < MAX_NODES) {
        m_lastHeartbeatSeq[srcNode] = hb->seq;
    }

    Fw::Logger::log("CspBridge: heartbeat node=%d state=%d uptime=%ds seq=%u\n", srcNode, hb->node_state, hb->uptime_s,
                    hb->seq);
}

void CspBridge ::handleHkPacket(U8 srcNode, const U8* data, U32 size) {
    if (size < sizeof(struct bac_hk_tlm)) {
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("HK packet too short"));
        return;
    }

    Fw::Logger::log("CspBridge: HK from node %d (%u bytes)\n", srcNode, size);
}

void CspBridge ::handleFdirAlert(U8 srcNode, const U8* data, U32 size) {
    if (size < sizeof(struct bac_fdir_alert)) {
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("FDIR alert too short"));
        return;
    }

    const auto* alert = reinterpret_cast<const struct bac_fdir_alert*>(data);

    char msg[80];
    (void)snprintf(msg, sizeof(msg), "FDIR node %d sev=%d code=0x%04X ctx=0x%08X", srcNode, alert->severity,
                   alert->error_code, alert->context);
    this->log_WARNING_HI_ERROR(Fw::String(msg));
}

void CspBridge ::handlePowerAlert(U8 srcNode, const U8* data, U32 size) {
    if (size < sizeof(struct bac_pwr_alert)) {
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("Power alert too short"));
        return;
    }

    const auto* alert = reinterpret_cast<const struct bac_pwr_alert*>(data);

    char msg[80];
    (void)snprintf(msg, sizeof(msg), "PWR node %d rail=%d type=%d meas=%dmV thresh=%dmV", srcNode, alert->rail_id,
                   alert->alert_type, alert->measured_mV, alert->threshold_mV);
    this->log_WARNING_HI_ERROR(Fw::String(msg));
}

// ------------------------------------------------------------------
// TX path
// ------------------------------------------------------------------

bool CspBridge ::sendCspPacket(U8 dstNode, U8 dstPort, const U8* data, U32 size) {
#ifdef BAC_HAS_LIBCSP
    if (!m_cspInitialized) {
        m_errCount++;
        return false;
    }

    csp_conn_t* conn = csp_connect(CSP_PRIO_NORM, dstNode, dstPort, CSP_RX_TIMEOUT_MS, CSP_O_NONE);
    if (conn == nullptr) {
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("CSP connect failed"));
        return false;
    }

    csp_packet_t* packet = csp_buffer_get(size);
    if (packet == nullptr) {
        csp_close(conn);
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("CSP buffer alloc failed"));
        return false;
    }

    std::memcpy(packet->data, data, size);
    packet->length = static_cast<uint16_t>(size);

    // csp_send() is void in libcsp v2 and takes ownership of the packet
    // (frees it internally), so there is no return value to check.
    csp_send(conn, packet);

    csp_close(conn);
    m_txCount++;
    this->log_DIAGNOSTIC_PACKET_TX(dstNode, dstPort, size);
    return true;
#else
    (void)dstNode;
    (void)dstPort;
    (void)data;
    (void)size;
    return false;
#endif
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void CspBridge ::schedIn_handler(FwIndexType portNum, U32 context) {
    // Emit telemetry channels
    this->tlmWrite_rxCount(m_rxCount);
    this->tlmWrite_txCount(m_txCount);
    this->tlmWrite_errCount(m_errCount);
    this->tlmWrite_lastRxNode(m_lastRxNode);
}

void CspBridge ::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(0, key);
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void CspBridge ::RESET_COUNTERS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    m_rxCount = 0;
    m_txCount = 0;
    m_errCount = 0;
    m_lastRxNode = 0;

    this->tlmWrite_rxCount(m_rxCount);
    this->tlmWrite_txCount(m_txCount);
    this->tlmWrite_errCount(m_errCount);
    this->tlmWrite_lastRxNode(m_lastRxNode);

    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace BacSbc
