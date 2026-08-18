// ======================================================================
// \title  CspInterface.cpp
// \brief  cpp file for the CSP transport driver component
// ======================================================================

#include "CspInterface.hpp"

#include <cstring>

#include <Fw/Logger/Logger.hpp>
#include <Fw/Types/String.hpp>

#ifdef BAC_HAS_LIBCSP
extern "C" {
#include <csp/csp.h>
#include <csp/drivers/can_socketcan.h>
#include <csp/interfaces/csp_if_can.h>
}
#endif

namespace Roci {

// ------------------------------------------------------------------
// Component construction and destruction
// ------------------------------------------------------------------

CspInterface ::CspInterface(const char* const compName)
    : CspInterfaceComponentBase(compName),
      m_rxTask(),
      m_routerTask(),
      m_running(false),
      m_cspInitialized(false) {}

CspInterface ::~CspInterface() {
    m_running = false;
}

void CspInterface ::configure(const char* canInterface) {
#ifdef BAC_HAS_LIBCSP
    // Initialize libcsp core
    csp_init();

    // Open the SocketCAN interface
    csp_iface_t* canIface = nullptr;
    int error = csp_can_socketcan_open_and_add_interface(canInterface, CSP_IF_CAN_DEFAULT_NAME, BAC_NODE_SBC,
                                                         500000,  // 500 kbps — matches MCU CAN configuration
                                                         true,    // promiscuous for bus monitoring
                                                         &canIface);
    if (error != CSP_ERR_NONE) {
        this->log_WARNING_HI_TRANSPORT_ERROR(Fw::String("Failed to open SocketCAN interface"));
        return;
    }
    if (canIface == nullptr) {
        this->log_WARNING_HI_TRANSPORT_ERROR(Fw::String("SocketCAN returned no CSP interface"));
        return;
    }

    // Adding an interface does not add a route. Mark this single flight CAN
    // interface as the default so locally generated traffic reaches the MCUs.
    canIface->is_default = 1;

    m_cspInitialized = true;
    m_running = true;

    // Start CSP router task. libcsp v2 has no csp_route_start_task(); a task
    // must pump csp_route_work() so incoming frames are routed to sockets.
    Os::Task::Arguments routerArgs(Os::TaskString("CspRouter"), routerTaskEntry, this);
    const Os::Task::Status routerStatus = m_routerTask.start(routerArgs);

    // Spawn the receive task.
    Os::Task::Arguments args(Os::TaskString("CspInterfaceRx"), rxTaskEntry, this);
    const Os::Task::Status rxStatus = m_rxTask.start(args);

    if (routerStatus != Os::Task::OP_OK || rxStatus != Os::Task::OP_OK) {
        m_running = false;
        m_cspInitialized = false;
        this->log_WARNING_HI_TRANSPORT_ERROR(Fw::String("Failed to start CSP worker task(s)"));
        return;
    }

    Fw::Logger::log("CspInterface: initialized (interface=%s, node=%d)\n", canInterface, BAC_NODE_SBC);
    this->log_ACTIVITY_HI_CONNECTED();
#else
    (void)canInterface;
    Fw::Logger::log("CspInterface: libcsp not available - stub mode\n");
    this->log_ACTIVITY_HI_CONNECTED();
#endif
}

// ------------------------------------------------------------------
// Worker tasks
// ------------------------------------------------------------------

void CspInterface ::rxTaskEntry(void* ptr) {
    FW_ASSERT(ptr != nullptr);
#ifdef BAC_HAS_LIBCSP
    CspInterface* self = static_cast<CspInterface*>(ptr);

    csp_socket_t sock;
    csp_bind(&sock, CSP_ANY);
    csp_listen(&sock, CSP_CONN_BACKLOG);

    while (self->m_running) {
        csp_conn_t* conn = csp_accept(&sock, CSP_TIMEOUT_MS);
        if (conn == nullptr) {
            continue;
        }

        csp_packet_t* packet = csp_read(conn, CSP_TIMEOUT_MS);
        if (packet != nullptr) {
            const U8 srcNode = csp_conn_src(conn);
            const U8 dstPort = csp_conn_dport(conn);

            if (self->isConnected_cspRecv_OutputPort(0)) {
                // Synchronous delivery: the client decodes on this task and
                // the packet stays valid for the duration of the call.
                Fw::Buffer payload(packet->data, packet->length);
                self->cspRecv_out(0, srcNode, dstPort, payload);
            }

            csp_buffer_free(packet);
        }

        csp_close(conn);
    }
#endif
}

void CspInterface ::routerTaskEntry(void* ptr) {
    FW_ASSERT(ptr != nullptr);
#ifdef BAC_HAS_LIBCSP
    CspInterface* self = static_cast<CspInterface*>(ptr);
    while (self->m_running) {
        (void)csp_route_work();
    }
#endif
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

Roci::CspStatus CspInterface ::cspSend_handler(FwIndexType portNum, U8 node, U8 cspPort, Fw::Buffer& payload) {
#ifdef BAC_HAS_LIBCSP
    if (!m_cspInitialized) {
        return CspStatus::CSP_ERROR;
    }

    csp_conn_t* conn = csp_connect(CSP_PRIO_NORM, node, cspPort, CSP_TIMEOUT_MS, CSP_O_NONE);
    if (conn == nullptr) {
        this->log_WARNING_HI_TRANSPORT_ERROR(Fw::String("CSP connect failed"));
        return CspStatus::CSP_ERROR;
    }

    csp_packet_t* packet = csp_buffer_get(payload.getSize());
    if (packet == nullptr) {
        csp_close(conn);
        this->log_WARNING_HI_TRANSPORT_ERROR(Fw::String("CSP buffer alloc failed"));
        return CspStatus::CSP_ERROR;
    }

    std::memcpy(packet->data, payload.getData(), payload.getSize());
    packet->length = static_cast<uint16_t>(payload.getSize());

    // csp_send() is void in libcsp v2 and takes ownership of the packet
    // (frees it internally), so there is no return value to check.
    csp_send(conn, packet);

    csp_close(conn);
    return CspStatus::CSP_OK;
#else
    (void)node;
    (void)cspPort;
    (void)payload;
    return CspStatus::CSP_ERROR;
#endif
}

Roci::CspStatus CspInterface ::cspTransact_handler(FwIndexType portNum,
                                                   U8 node,
                                                   U8 cspPort,
                                                   Fw::Buffer& txPayload,
                                                   Fw::Buffer& rxPayload) {
#ifdef BAC_HAS_LIBCSP
    // Fw::Buffer carries its writable capacity in size. Preserve it before
    // clearing the logical response length for the caller.
    const U32 rxCapacity = static_cast<U32>(rxPayload.getSize());
    rxPayload.setSize(0);
    if (!m_cspInitialized) {
        return CspStatus::CSP_ERROR;
    }

    csp_conn_t* conn = csp_connect(CSP_PRIO_NORM, node, cspPort, CSP_TIMEOUT_MS, CSP_O_NONE);
    if (conn == nullptr) {
        this->log_WARNING_HI_TRANSPORT_ERROR(Fw::String("CSP connect failed"));
        return CspStatus::CSP_ERROR;
    }

    csp_packet_t* packet = csp_buffer_get(txPayload.getSize());
    if (packet == nullptr) {
        csp_close(conn);
        this->log_WARNING_HI_TRANSPORT_ERROR(Fw::String("CSP buffer alloc failed"));
        return CspStatus::CSP_ERROR;
    }

    std::memcpy(packet->data, txPayload.getData(), txPayload.getSize());
    packet->length = static_cast<uint16_t>(txPayload.getSize());
    csp_send(conn, packet);

    // The MCU services reply on the same connection (see command.c / param.c
    // on the small-node side); block for that single reply.
    csp_packet_t* reply = csp_read(conn, CSP_TIMEOUT_MS);
    if (reply == nullptr) {
        csp_close(conn);
        return CspStatus::CSP_ERROR;
    }

    const U32 len = (reply->length < rxCapacity) ? reply->length : rxCapacity;
    std::memcpy(rxPayload.getData(), reply->data, len);
    rxPayload.setSize(len);
    csp_buffer_free(reply);
    csp_close(conn);
    return CspStatus::CSP_OK;
#else
    (void)node;
    (void)cspPort;
    (void)txPayload;
    rxPayload.setSize(0);
    return CspStatus::CSP_ERROR;
#endif
}

}  // namespace Roci
