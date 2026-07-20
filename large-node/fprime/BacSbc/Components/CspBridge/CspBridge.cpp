// ======================================================================
// \title  CspBridge.cpp
// \author nate
// \brief  cpp file for CspBridge component implementation class
// ======================================================================

#include "CspBridge.hpp"

#include <cstring>

#include <Fw/Logger/Logger.hpp>
#include <Fw/Types/String.hpp>

namespace BacSbc {

// The FPP-facing enums mirror the shared C wire enums; a drift between the two
// would silently corrupt commands on the bus, so pin them at compile time.
static_assert(static_cast<int>(McuNode::MCU1) == BAC_NODE_MCU1, "McuNode::MCU1 must match bac/node_ids.h");
static_assert(static_cast<int>(McuNode::MCU2) == BAC_NODE_MCU2, "McuNode::MCU2 must match bac/node_ids.h");
static_assert(static_cast<int>(McuNode::EPS) == BAC_NODE_EPS, "McuNode::EPS must match bac/node_ids.h");
static_assert(static_cast<int>(McuCmdId::NOP) == BAC_CMD_NOP, "McuCmdId::NOP must match bac_cmd_id");
static_assert(static_cast<int>(McuCmdId::SET_RAIL) == BAC_CMD_SET_RAIL, "McuCmdId::SET_RAIL must match bac_cmd_id");
static_assert(static_cast<int>(McuCmdId::SET_CHARGER) == BAC_CMD_SET_CHARGER,
              "McuCmdId::SET_CHARGER must match bac_cmd_id");
static_assert(static_cast<int>(McuCmdId::SET_LSW_DIAG) == BAC_CMD_SET_LSW_DIAG,
              "McuCmdId::SET_LSW_DIAG must match bac_cmd_id");
static_assert(static_cast<int>(McuCmdId::ENTER_SAFE) == BAC_CMD_ENTER_SAFE,
              "McuCmdId::ENTER_SAFE must match bac_cmd_id");
static_assert(static_cast<int>(McuCmdId::EXIT_SAFE) == BAC_CMD_EXIT_SAFE, "McuCmdId::EXIT_SAFE must match bac_cmd_id");
static_assert(static_cast<int>(McuCmdId::REBOOT) == BAC_CMD_REBOOT, "McuCmdId::REBOOT must match bac_cmd_id");
static_assert(static_cast<int>(McuParamId::RAIL_MON_MS) == BAC_PARAM_RAIL_MON_MS,
              "McuParamId::RAIL_MON_MS must match bac_param_id");
static_assert(static_cast<int>(McuParamId::RAIL_RETRIES) == BAC_PARAM_RAIL_RETRIES,
              "McuParamId::RAIL_RETRIES must match bac_param_id");
static_assert(static_cast<int>(McuParamId::PGOOD_TO_MS) == BAC_PARAM_PGOOD_TO_MS,
              "McuParamId::PGOOD_TO_MS must match bac_param_id");
static_assert(static_cast<int>(McuParamId::HK_PUB_MS) == BAC_PARAM_HK_PUB_MS,
              "McuParamId::HK_PUB_MS must match bac_param_id");
static_assert(static_cast<int>(McuParamId::UV_3V3_MV) == BAC_PARAM_3V3_UV_MV,
              "McuParamId::UV_3V3_MV must match bac_param_id");
static_assert(static_cast<int>(McuParamId::OV_3V3_MV) == BAC_PARAM_3V3_OV_MV,
              "McuParamId::OV_3V3_MV must match bac_param_id");
static_assert(static_cast<int>(McuParamId::OC_3V3_MA) == BAC_PARAM_3V3_OC_MA,
              "McuParamId::OC_3V3_MA must match bac_param_id");
static_assert(static_cast<int>(McuParamId::UV_5V_MV) == BAC_PARAM_5V_UV_MV,
              "McuParamId::UV_5V_MV must match bac_param_id");
static_assert(static_cast<int>(McuParamId::OV_5V_MV) == BAC_PARAM_5V_OV_MV,
              "McuParamId::OV_5V_MV must match bac_param_id");
static_assert(static_cast<int>(McuParamId::OC_5V_MA) == BAC_PARAM_5V_OC_MA,
              "McuParamId::OC_5V_MA must match bac_param_id");
static_assert(static_cast<int>(McuParamId::BAT_UV_MV) == BAC_PARAM_BAT_UV_MV,
              "McuParamId::BAT_UV_MV must match bac_param_id");
static_assert(static_cast<int>(McuParamId::BAT_OV_MV) == BAC_PARAM_BAT_OV_MV,
              "McuParamId::BAT_OV_MV must match bac_param_id");
static_assert(static_cast<int>(McuParamId::OT_MC) == BAC_PARAM_OT_MC, "McuParamId::OT_MC must match bac_param_id");

//! CSP node addresses monitored for heartbeat loss.
static constexpr U8 TRACKED_NODES[] = {BAC_NODE_MCU1, BAC_NODE_MCU2, BAC_NODE_EPS};

//! Wrap a raw CSP node address in the FPP enum for event reporting. Only used
//! for MCU-node addresses (TRACKED_NODES / command targets), which the enum
//! covers by construction.
static McuNode toMcuNode(U8 node) {
    return McuNode(static_cast<McuNode::T>(node));
}

// ------------------------------------------------------------------
// Component construction and destruction
// ------------------------------------------------------------------

CspBridge ::CspBridge(const char* const compName)
    : CspBridgeComponentBase(compName),
      m_rxCount(0),
      m_txCount(0),
      m_errCount(0),
      m_lastRxNode(0),
      m_cmdSeq(0),
      m_tick(1) {
    std::memset(m_lastHeartbeatSeq, 0, sizeof(m_lastHeartbeatSeq));
    std::memset(m_lastTimeSyncTick, 0, sizeof(m_lastTimeSyncTick));
    for (U32 i = 0; i < MAX_NODES; i++) {
        m_lastHeartbeatTick[i] = 0;
        m_nodeLost[i] = false;
    }
}

CspBridge ::~CspBridge() {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void CspBridge ::schedIn_handler(FwIndexType portNum, U32 context) {
    const U32 tick = m_tick.fetch_add(1) + 1;

    // Heartbeat-loss scan: latch NODE_LOST once per outage for every tracked
    // node that has been seen but stayed silent past the timeout window.
    U8 alive = 0;
    for (const U8 node : TRACKED_NODES) {
        const U32 lastTick = m_lastHeartbeatTick[node].load();
        if (lastTick == 0) {
            continue;  // never seen on the bus; nothing to lose
        }
        const bool timedOut = (tick - lastTick) > HEARTBEAT_TIMEOUT_S;
        if (timedOut) {
            if (!m_nodeLost[node].exchange(true)) {
                this->log_WARNING_HI_NODE_LOST(toMcuNode(node));
            }
        } else if (!m_nodeLost[node].load()) {
            alive = static_cast<U8>(alive | (1U << node));
        }
    }

    // Automatic time distribution: keep every alive node's RTC disciplined.
    // The first sync happens right after a node's first heartbeat (so a
    // freshly-booted MCU gets its clock within seconds), then periodically.
    // The attempt tick advances even on failure so a dead link retries at the
    // sync interval instead of every second.
    for (const U8 node : TRACKED_NODES) {
        if ((alive & (1U << node)) == 0U) {
            continue;
        }
        const U32 lastSync = m_lastTimeSyncTick[node];
        if ((lastSync == 0U) || ((tick - lastSync) >= TIME_SYNC_INTERVAL_S)) {
            m_lastTimeSyncTick[node] = tick;
            (void)this->sendTimeToNode(node);
        }
    }

    // Emit telemetry channels
    this->tlmWrite_rxCount(m_rxCount);
    this->tlmWrite_txCount(m_txCount);
    this->tlmWrite_errCount(m_errCount);
    this->tlmWrite_lastRxNode(m_lastRxNode);
    this->tlmWrite_aliveNodes(alive);
}

void CspBridge ::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(0, key);
}

void CspBridge ::cspRecv_handler(FwIndexType portNum, U8 node, U8 cspPort, Fw::Buffer& payload) {
    m_rxCount++;
    m_lastRxNode = node;
    this->log_DIAGNOSTIC_PACKET_RX(node, cspPort, static_cast<U32>(payload.getSize()));
    this->handleCspPacket(node, cspPort, payload.getData(), static_cast<U32>(payload.getSize()));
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
        m_lastHeartbeatTick[srcNode] = m_tick.load();
        // Recovery edge: a heartbeat while the node is latched lost.
        if (m_nodeLost[srcNode].exchange(false)) {
            this->log_ACTIVITY_HI_NODE_RECOVERED(toMcuNode(srcNode));
        }
    }

    Fw::Logger::log("CspBridge: heartbeat node=%d state=%d uptime=%ds seq=%u\n", srcNode, hb->node_state, hb->uptime_s,
                    hb->seq);
}

void CspBridge ::handleHkPacket(U8 srcNode, const U8* data, U32 size) {
    if (size < sizeof(struct bac_mcu_hk_pkt)) {
        m_errCount++;
        this->log_WARNING_HI_ERROR(Fw::String("HK packet too short"));
        return;
    }

    const auto* hk = reinterpret_cast<const struct bac_mcu_hk_pkt*>(data);

    const NodeHk tlm(hk->vbus_mV, hk->ibus_mA, hk->power_mW, hk->mcu_temp_mC, hk->pwr_rail_state,
                     hk->node_state, hk->uptime_s, hk->rtc_epoch, hk->can_tx_count,
                     hk->can_rx_count, hk->can_err_count);

    switch (srcNode) {
        case BAC_NODE_MCU1:
            this->tlmWrite_mcu1Hk(tlm);
            break;
        case BAC_NODE_MCU2:
            this->tlmWrite_mcu2Hk(tlm);
            break;
        case BAC_NODE_EPS:
            this->tlmWrite_epsHk(tlm);
            break;
        default:
            m_errCount++;
            Fw::Logger::log("CspBridge: HK from unknown node %d\n", srcNode);
            break;
    }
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
// TX helpers (thin wrappers over the driver ports)
// ------------------------------------------------------------------

bool CspBridge ::sendCspPacket(U8 dstNode, U8 dstPort, const U8* data, U32 size) {
    if (!this->isConnected_cspSend_OutputPort(0)) {
        m_errCount++;
        return false;
    }

    Fw::Buffer payload(const_cast<U8*>(data), static_cast<FwSizeType>(size));
    const Roci::CspStatus status = this->cspSend_out(0, dstNode, dstPort, payload);
    if (status != Roci::CspStatus::CSP_OK) {
        m_errCount++;
        return false;
    }

    m_txCount++;
    this->log_DIAGNOSTIC_PACKET_TX(dstNode, dstPort, size);
    return true;
}

I32 CspBridge ::transactCsp(U8 dstNode, U8 dstPort, const U8* tx, U32 txSize, U8* rx, U32 rxCap) {
    if (!this->isConnected_cspTransact_OutputPort(0)) {
        m_errCount++;
        return -1;
    }

    Fw::Buffer txPayload(const_cast<U8*>(tx), static_cast<FwSizeType>(txSize));
    Fw::Buffer rxPayload(rx, static_cast<FwSizeType>(rxCap));
    const Roci::CspStatus status = this->cspTransact_out(0, dstNode, dstPort, txPayload, rxPayload);
    if (status != Roci::CspStatus::CSP_OK) {
        return -1;
    }

    m_txCount++;
    this->log_DIAGNOSTIC_PACKET_TX(dstNode, dstPort, txSize);
    return static_cast<I32>(rxPayload.getSize());
}

bool CspBridge ::sendTimeToNode(U8 node) {
    const Fw::Time now = this->getTime();

    struct bac_time_msg msg;
    if (!buildTimeMsg(msg, now.getSeconds(), now.getUSeconds())) {
        this->log_WARNING_LO_MCU_TIME_SKIPPED(now.getSeconds());
        return false;
    }

    const bool sent =
        this->sendCspPacket(node, BAC_PORT_TIME, reinterpret_cast<const U8*>(&msg), static_cast<U32>(sizeof(msg)));
    if (sent) {
        this->log_ACTIVITY_LO_MCU_TIME_SENT(toMcuNode(node), msg.epoch);
    }
    return sent;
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

void CspBridge ::SEND_MCU_CMD_cmdHandler(FwOpcodeType opCode,
                                         U32 cmdSeq,
                                         BacSbc::McuNode node,
                                         BacSbc::McuCmdId cmdId,
                                         U8 arg0,
                                         U8 arg1) {
    const U8 dstNode = static_cast<U8>(node.e);
    const U8 rawCmdId = static_cast<U8>(cmdId.e);
    const U16 seq = m_cmdSeq++;

    struct bac_cmd_msg msg;
    buildCmdMsg(msg, rawCmdId, dstNode, seq, arg0, arg1);

    U8 rxBuf[sizeof(struct bac_cmd_resp)] = {0};
    const I32 got = this->transactCsp(dstNode, BAC_PORT_CMD, reinterpret_cast<const U8*>(&msg),
                                      static_cast<U32>(sizeof(msg)), rxBuf, static_cast<U32>(sizeof(rxBuf)));

    I8 status = 0;
    if (parseCmdResp(rxBuf, got, rawCmdId, seq, status)) {
        this->log_ACTIVITY_HI_MCU_CMD_ACK(node, cmdId, seq, status);
        // OK means the MCU executed the command (status 0), not merely that
        // the packet left: a negative echoed status fails the F Prime command
        // so sequences stop instead of running past a refused step.
        this->cmdResponse_out(opCode, cmdSeq,
                              (status == 0) ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        m_errCount++;
        this->log_WARNING_HI_MCU_CMD_NO_REPLY(node, cmdId, seq);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

void CspBridge ::SET_MCU_TIME_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, BacSbc::McuNode node) {
    const bool ok = this->sendTimeToNode(static_cast<U8>(node.e));
    this->cmdResponse_out(opCode, cmdSeq, ok ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
}

void CspBridge ::SEND_MCU_SYNC_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, BacSbc::McuNode node) {
    const U8 dstNode = static_cast<U8>(node.e);
    // The MCU sync server ignores the payload; the connection is the event.
    const U8 trigger = 0;
    const bool ok = this->sendCspPacket(dstNode, BAC_PORT_SYNC, &trigger, static_cast<U32>(sizeof(trigger)));
    if (ok) {
        this->log_ACTIVITY_LO_MCU_SYNC_SENT(node);
    }
    this->cmdResponse_out(opCode, cmdSeq, ok ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
}

void CspBridge ::READ_MCU_PARAM_cmdHandler(FwOpcodeType opCode,
                                           U32 cmdSeq,
                                           BacSbc::McuNode node,
                                           BacSbc::McuParamId param) {
    const U8 dstNode = static_cast<U8>(node.e);
    const U16 paramId = static_cast<U16>(param.e);

    struct bac_param_req req;
    std::memset(&req, 0, sizeof(req));
    req.param_id = paramId;

    U8 rxBuf[sizeof(struct bac_param_resp)] = {0};
    const I32 got = this->transactCsp(dstNode, BAC_PORT_PARAM, reinterpret_cast<const U8*>(&req),
                                      static_cast<U32>(sizeof(req)), rxBuf, static_cast<U32>(sizeof(rxBuf)));

    I8 status = 0;
    I32 value = 0;
    if (!parseParamResp(rxBuf, got, paramId, status, value)) {
        m_errCount++;
        this->log_WARNING_HI_MCU_PARAM_NO_REPLY(node, param);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }

    if (status == 0) {
        this->log_ACTIVITY_HI_MCU_PARAM_VALUE(node, param, value);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_WARNING_HI_MCU_PARAM_READ_FAIL(node, param, status);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

// ------------------------------------------------------------------
// Pure wire-format helpers
// ------------------------------------------------------------------

void CspBridge ::buildCmdMsg(struct bac_cmd_msg& msg, U8 cmdId, U8 targetNode, U16 seq, U8 arg0, U8 arg1) {
    std::memset(&msg, 0, sizeof(msg));
    msg.cmd_id = cmdId;
    msg.target_node = targetNode;
    msg.seq = seq;
    msg.payload[0] = arg0;
    msg.payload[1] = arg1;
}

bool CspBridge ::parseCmdResp(const U8* data, I32 size, U8 expectCmdId, U16 expectSeq, I8& status) {
    if ((data == nullptr) || (size < static_cast<I32>(sizeof(struct bac_cmd_resp)))) {
        return false;
    }
    const auto* resp = reinterpret_cast<const struct bac_cmd_resp*>(data);
    // The MCU echoes cmd_id and seq; a mismatch means this reply is not for
    // the request we sent (stale connection data or a misbehaving node).
    if ((resp->cmd_id != expectCmdId) || (resp->seq != expectSeq)) {
        return false;
    }
    status = resp->status;
    return true;
}

bool CspBridge ::buildTimeMsg(struct bac_time_msg& msg, U32 epochSeconds, U32 microseconds) {
    std::memset(&msg, 0, sizeof(msg));
    // Same validity floor the MCU time server enforces (shared in msg_defs.h):
    // an SBC clock below it is simply not set yet, so sending it would only
    // get rejected on the other side.
    if (epochSeconds < BAC_TIME_EPOCH_MIN) {
        return false;
    }
    msg.epoch = epochSeconds;
    msg.subsec_us = microseconds;
    msg.source = BAC_TIME_GND;
    msg.accuracy = 0;
    return true;
}

bool CspBridge ::parseParamResp(const U8* data, I32 size, U16 expectParamId, I8& status, I32& value) {
    if ((data == nullptr) || (size < static_cast<I32>(sizeof(struct bac_param_resp)))) {
        return false;
    }
    const auto* resp = reinterpret_cast<const struct bac_param_resp*>(data);
    // Accept an echoed id, or any negative status: the MCU answers a
    // malformed request with id 0 and -EMSGSIZE (see param.c).
    if ((resp->param_id != expectParamId) && (resp->status >= 0)) {
        return false;
    }
    status = resp->status;
    value = resp->value;
    return true;
}

}  // namespace BacSbc
