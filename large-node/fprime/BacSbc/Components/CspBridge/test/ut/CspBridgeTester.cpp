// ======================================================================
// \title  CspBridgeTester.cpp
// \brief  cpp file for CspBridge unit tests
// ======================================================================

#include "CspBridgeTester.hpp"

#include <cerrno>
#include <cstring>

namespace BacSbc {

CspBridgeTester ::CspBridgeTester()
    : CspBridgeGTestBase("Tester", CspBridgeTester::MAX_HISTORY_SIZE), component("CspBridge") {
    this->initComponents();
    this->connectPorts();
    // A plausible mission-time default; individual tests override as needed.
    this->setTestTime(Fw::Time(1800000000U, 0U));
}

CspBridgeTester ::~CspBridgeTester() {}

// ----------------------------------------------------------------------
// Simulated CSP bus
// ----------------------------------------------------------------------

void CspBridgeTester ::capture(U8 node, U8 cspPort, const Fw::Buffer& payload) {
    txCalls++;
    lastTxNode = node;
    lastTxPort = cspPort;
    lastTxSize = static_cast<U32>(payload.getSize());
    std::memset(lastTxData, 0, sizeof(lastTxData));
    std::memcpy(lastTxData, payload.getData(), (lastTxSize < CAPTURE_MAX) ? lastTxSize : CAPTURE_MAX);
}

Roci::CspStatus CspBridgeTester ::from_cspSend_handler(FwIndexType portNum, U8 node, U8 cspPort, Fw::Buffer& payload) {
    this->capture(node, cspPort, payload);
    return oneWayResult;
}

Roci::CspStatus CspBridgeTester ::from_cspTransact_handler(FwIndexType portNum,
                                                           U8 node,
                                                           U8 cspPort,
                                                           Fw::Buffer& txPayload,
                                                           Fw::Buffer& rxPayload) {
    this->capture(node, cspPort, txPayload);
    if (replySize < 0) {
        rxPayload.setSize(0);
        return Roci::CspStatus::CSP_ERROR;
    }
    const U32 len =
        (static_cast<U32>(replySize) < rxPayload.getSize()) ? static_cast<U32>(replySize)
                                                            : static_cast<U32>(rxPayload.getSize());
    std::memcpy(rxPayload.getData(), replyData, len);
    rxPayload.setSize(len);
    return Roci::CspStatus::CSP_OK;
}

void CspBridgeTester ::from_pingOut_handler(FwIndexType portNum, U32 key) {
    // health ping replies are not exercised by these tests
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void CspBridgeTester ::injectPacket(U8 node, U8 cspPort, const U8* data, U32 size) {
    // The driver delivers packets by synchronous port call with a transient
    // buffer; do exactly the same here.
    Fw::Buffer payload(const_cast<U8*>(data), static_cast<FwSizeType>(size));
    this->invoke_to_cspRecv(0, node, cspPort, payload);
}

void CspBridgeTester ::injectHeartbeat(U8 node, U32 seq) {
    struct bac_heartbeat_msg hb;
    std::memset(&hb, 0, sizeof(hb));
    hb.node_state = BAC_STATE_NOMINAL;
    hb.error_count = 0;
    hb.uptime_s = 123;
    hb.seq = seq;
    this->injectPacket(node, BAC_PORT_HEARTBEAT, reinterpret_cast<const U8*>(&hb), static_cast<U32>(sizeof(hb)));
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void CspBridgeTester ::test_wire_formats() {
    // Wire sizes pinned by TN-001; a drift here breaks MCU interop.
    static_assert(sizeof(struct bac_cmd_msg) == 20, "bac_cmd_msg wire size");
    static_assert(sizeof(struct bac_cmd_resp) == 4, "bac_cmd_resp wire size");
    static_assert(sizeof(struct bac_time_msg) == 10, "bac_time_msg wire size");
    static_assert(sizeof(struct bac_param_req) == 2, "bac_param_req wire size");
    static_assert(sizeof(struct bac_param_resp) == 8, "bac_param_resp wire size");

    // buildCmdMsg: byte-exact little-endian layout
    struct bac_cmd_msg cmd;
    CspBridge::buildCmdMsg(cmd, BAC_CMD_SET_RAIL, BAC_NODE_EPS, 0x0201U, 3, 1);
    const U8* raw = reinterpret_cast<const U8*>(&cmd);
    EXPECT_EQ(raw[0], BAC_CMD_SET_RAIL);
    EXPECT_EQ(raw[1], BAC_NODE_EPS);
    EXPECT_EQ(raw[2], 0x01);  // seq LSB
    EXPECT_EQ(raw[3], 0x02);  // seq MSB
    EXPECT_EQ(raw[4], 3);     // payload[0]
    EXPECT_EQ(raw[5], 1);     // payload[1]
    for (U32 i = 6; i < sizeof(cmd); i++) {
        EXPECT_EQ(raw[i], 0) << "cmd byte " << i;
    }

    // parseCmdResp: valid echo
    struct bac_cmd_resp resp;
    std::memset(&resp, 0, sizeof(resp));
    resp.cmd_id = BAC_CMD_SET_RAIL;
    resp.seq = 0x0201U;
    resp.status = -5;
    I8 status = 0;
    EXPECT_TRUE(CspBridge::parseCmdResp(reinterpret_cast<const U8*>(&resp), sizeof(resp), BAC_CMD_SET_RAIL, 0x0201U,
                                        status));
    EXPECT_EQ(status, -5);
    // short buffer
    EXPECT_FALSE(
        CspBridge::parseCmdResp(reinterpret_cast<const U8*>(&resp), sizeof(resp) - 1, BAC_CMD_SET_RAIL, 0x0201U,
                                status));
    // timeout sentinel
    EXPECT_FALSE(CspBridge::parseCmdResp(reinterpret_cast<const U8*>(&resp), -1, BAC_CMD_SET_RAIL, 0x0201U, status));
    // wrong echo (stale reply)
    EXPECT_FALSE(
        CspBridge::parseCmdResp(reinterpret_cast<const U8*>(&resp), sizeof(resp), BAC_CMD_SET_RAIL, 0x0202U, status));
    EXPECT_FALSE(
        CspBridge::parseCmdResp(reinterpret_cast<const U8*>(&resp), sizeof(resp), BAC_CMD_NOP, 0x0201U, status));

    // buildTimeMsg: floor enforcement and field mapping
    struct bac_time_msg tm;
    EXPECT_FALSE(CspBridge::buildTimeMsg(tm, BAC_TIME_EPOCH_MIN - 1U, 0U));
    EXPECT_TRUE(CspBridge::buildTimeMsg(tm, BAC_TIME_EPOCH_MIN, 250000U));
    EXPECT_EQ(tm.epoch, BAC_TIME_EPOCH_MIN);
    EXPECT_EQ(tm.subsec_us, 250000U);
    EXPECT_EQ(tm.source, BAC_TIME_GND);
    EXPECT_EQ(tm.accuracy, 0);

    // parseParamResp: echoed id, malformed-request echo, mismatch, short
    struct bac_param_resp presp;
    std::memset(&presp, 0, sizeof(presp));
    presp.param_id = BAC_PARAM_3V3_UV_MV;
    presp.status = 0;
    presp.value = 3300;
    I32 value = 0;
    EXPECT_TRUE(CspBridge::parseParamResp(reinterpret_cast<const U8*>(&presp), sizeof(presp), BAC_PARAM_3V3_UV_MV,
                                          status, value));
    EXPECT_EQ(status, 0);
    EXPECT_EQ(value, 3300);
    // the MCU answers a malformed request with id 0 and a negative status
    presp.param_id = 0;
    presp.status = -90;
    EXPECT_TRUE(CspBridge::parseParamResp(reinterpret_cast<const U8*>(&presp), sizeof(presp), BAC_PARAM_3V3_UV_MV,
                                          status, value));
    EXPECT_EQ(status, -90);
    // an unrelated positive-status reply is rejected
    presp.param_id = BAC_PARAM_OT_MC;
    presp.status = 0;
    EXPECT_FALSE(CspBridge::parseParamResp(reinterpret_cast<const U8*>(&presp), sizeof(presp), BAC_PARAM_3V3_UV_MV,
                                           status, value));
    EXPECT_FALSE(CspBridge::parseParamResp(reinterpret_cast<const U8*>(&presp), sizeof(presp) - 1,
                                           BAC_PARAM_3V3_UV_MV, status, value));
}

void CspBridgeTester ::test_hk_decode() {
    struct bac_mcu_hk_pkt hk;
    std::memset(&hk, 0, sizeof(hk));
    hk.uptime_s = 3600;
    hk.rtc_epoch = 1800000123U;
    hk.vbus_mV = 7400;
    hk.ibus_mA = -150;
    hk.power_mW = 1110;
    hk.mcu_temp_mC = 25500;
    hk.can_tx_count = 42;
    hk.can_rx_count = 43;
    hk.can_err_count = 2;
    hk.node_state = BAC_STATE_NOMINAL;
    hk.pwr_rail_state = BAC_PWR_ST_VREG1_EN | BAC_PWR_ST_VREG1_PGOOD | BAC_PWR_ST_AUX_EN;

    const NodeHk expected(7400, -150, 1110, 25500, hk.pwr_rail_state, BAC_STATE_NOMINAL, 3600, 1800000123U, 42, 43, 2);

    // EPS node routes to the epsHk channel
    this->injectPacket(BAC_NODE_EPS, BAC_PORT_HK, reinterpret_cast<const U8*>(&hk), static_cast<U32>(sizeof(hk)));
    ASSERT_TLM_epsHk_SIZE(1);
    ASSERT_TLM_epsHk(0, expected);
    ASSERT_TLM_mcu1Hk_SIZE(0);
    ASSERT_TLM_mcu2Hk_SIZE(0);

    // MCU1 / MCU2 route to their own channels
    this->injectPacket(BAC_NODE_MCU1, BAC_PORT_HK, reinterpret_cast<const U8*>(&hk), static_cast<U32>(sizeof(hk)));
    this->injectPacket(BAC_NODE_MCU2, BAC_PORT_HK, reinterpret_cast<const U8*>(&hk), static_cast<U32>(sizeof(hk)));
    ASSERT_TLM_mcu1Hk_SIZE(1);
    ASSERT_TLM_mcu2Hk_SIZE(1);
    ASSERT_TLM_epsHk_SIZE(1);
}

void CspBridgeTester ::test_short_packets() {
    U8 junk[4] = {1, 2, 3, 4};
    this->injectPacket(BAC_NODE_EPS, BAC_PORT_HEARTBEAT, junk, sizeof(junk));
    this->injectPacket(BAC_NODE_EPS, BAC_PORT_HK, junk, sizeof(junk));
    this->injectPacket(BAC_NODE_EPS, BAC_PORT_FDIR, junk, sizeof(junk));
    this->injectPacket(BAC_NODE_EPS, BAC_PORT_PWR_ALERT, junk, sizeof(junk));
    ASSERT_EVENTS_ERROR_SIZE(4);
    // no telemetry decoded from any of them
    ASSERT_TLM_epsHk_SIZE(0);
}

void CspBridgeTester ::test_heartbeat_loss_recovery() {
    // Phase 1: heartbeat arrives, node shows alive
    this->injectHeartbeat(BAC_NODE_EPS, 1);
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_NODE_LOST_SIZE(0);
    ASSERT_TLM_aliveNodes(0, static_cast<U8>(1U << BAC_NODE_EPS));
    this->clearHistory();

    // Phase 2: silence past the timeout latches NODE_LOST exactly once
    for (U32 i = 0; i < (CspBridge::HEARTBEAT_TIMEOUT_S + 3); i++) {
        this->invoke_to_schedIn(0, 0);
    }
    ASSERT_EVENTS_NODE_LOST_SIZE(1);
    ASSERT_EVENTS_NODE_LOST(0, McuNode(McuNode::EPS));
    // latest liveness sample shows the node gone
    const U32 aliveSamples = this->tlmHistory_aliveNodes->size();
    ASSERT_GT(aliveSamples, 0u);
    ASSERT_TLM_aliveNodes(aliveSamples - 1, 0);
    this->clearHistory();

    // Phase 3: a fresh heartbeat fires the recovery edge
    this->injectHeartbeat(BAC_NODE_EPS, 2);
    ASSERT_EVENTS_NODE_RECOVERED_SIZE(1);
    ASSERT_EVENTS_NODE_RECOVERED(0, McuNode(McuNode::EPS));
    this->invoke_to_schedIn(0, 0);
    ASSERT_TLM_aliveNodes(0, static_cast<U8>(1U << BAC_NODE_EPS));
}

void CspBridgeTester ::test_send_mcu_cmd_ok() {
    const U16 seq = 0;  // fresh component: bac_cmd_msg sequence starts at zero

    struct bac_cmd_resp resp;
    std::memset(&resp, 0, sizeof(resp));
    resp.cmd_id = BAC_CMD_SET_RAIL;
    resp.seq = seq;
    resp.status = 0;
    std::memcpy(this->replyData, &resp, sizeof(resp));
    this->replySize = static_cast<I32>(sizeof(resp));

    this->sendCmd_SEND_MCU_CMD(0, 10, McuNode(McuNode::EPS), McuCmdId(McuCmdId::SET_RAIL), BAC_RAIL_5V_MAIN, 1);
    this->dispatchOne();

    // What went on the bus: a 20-byte bac_cmd_msg to EPS port 12
    EXPECT_EQ(this->txCalls, 1u);
    EXPECT_EQ(this->lastTxNode, BAC_NODE_EPS);
    EXPECT_EQ(this->lastTxPort, BAC_PORT_CMD);
    EXPECT_EQ(this->lastTxSize, sizeof(struct bac_cmd_msg));
    EXPECT_EQ(this->lastTxData[0], BAC_CMD_SET_RAIL);
    EXPECT_EQ(this->lastTxData[1], BAC_NODE_EPS);
    EXPECT_EQ(this->lastTxData[2], static_cast<U8>(seq & 0xFFU));
    EXPECT_EQ(this->lastTxData[3], static_cast<U8>(seq >> 8));
    EXPECT_EQ(this->lastTxData[4], BAC_RAIL_5V_MAIN);
    EXPECT_EQ(this->lastTxData[5], 1);

    ASSERT_EVENTS_MCU_CMD_ACK_SIZE(1);
    ASSERT_EVENTS_MCU_CMD_ACK(0, McuNode(McuNode::EPS), McuCmdId(McuCmdId::SET_RAIL), seq, 0);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SEND_MCU_CMD, 10, Fw::CmdResponse::OK);
}

void CspBridgeTester ::test_send_mcu_cmd_refused() {
    const U16 seq = 0;

    struct bac_cmd_resp resp;
    std::memset(&resp, 0, sizeof(resp));
    resp.cmd_id = BAC_CMD_SET_RAIL;
    resp.seq = seq;
    resp.status = -EINVAL;
    std::memcpy(this->replyData, &resp, sizeof(resp));
    this->replySize = static_cast<I32>(sizeof(resp));

    this->sendCmd_SEND_MCU_CMD(0, 11, McuNode(McuNode::EPS), McuCmdId(McuCmdId::SET_RAIL), 99, 1);
    this->dispatchOne();

    // The MCU answered, so the ack event carries the refusal...
    ASSERT_EVENTS_MCU_CMD_ACK_SIZE(1);
    ASSERT_EVENTS_MCU_CMD_ACK(0, McuNode(McuNode::EPS), McuCmdId(McuCmdId::SET_RAIL), seq, static_cast<I8>(-EINVAL));
    // ...and the F Prime command fails so sequences stop.
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SEND_MCU_CMD, 11, Fw::CmdResponse::EXECUTION_ERROR);
}

void CspBridgeTester ::test_send_mcu_cmd_no_reply() {
    // Timeout: no reply at all (command seq 0)
    this->replySize = -1;
    this->sendCmd_SEND_MCU_CMD(0, 12, McuNode(McuNode::EPS), McuCmdId(McuCmdId::NOP), 0, 0);
    this->dispatchOne();
    ASSERT_EVENTS_MCU_CMD_NO_REPLY_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SEND_MCU_CMD, 12, Fw::CmdResponse::EXECUTION_ERROR);
    this->clearHistory();

    // A reply that does not echo our sequence is equally invalid (seq 1 now)
    struct bac_cmd_resp resp;
    std::memset(&resp, 0, sizeof(resp));
    resp.cmd_id = BAC_CMD_NOP;
    resp.seq = 2;  // component will use seq 1
    resp.status = 0;
    std::memcpy(this->replyData, &resp, sizeof(resp));
    this->replySize = static_cast<I32>(sizeof(resp));

    this->sendCmd_SEND_MCU_CMD(0, 13, McuNode(McuNode::EPS), McuCmdId(McuCmdId::NOP), 0, 0);
    this->dispatchOne();
    ASSERT_EVENTS_MCU_CMD_NO_REPLY_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SEND_MCU_CMD, 13, Fw::CmdResponse::EXECUTION_ERROR);
}

void CspBridgeTester ::test_set_mcu_time_ok() {
    this->setTestTime(Fw::Time(1800000000U, 250000U));

    this->sendCmd_SET_MCU_TIME(0, 20, McuNode(McuNode::EPS));
    this->dispatchOne();

    EXPECT_EQ(this->txCalls, 1u);
    EXPECT_EQ(this->lastTxNode, BAC_NODE_EPS);
    EXPECT_EQ(this->lastTxPort, BAC_PORT_TIME);
    EXPECT_EQ(this->lastTxSize, sizeof(struct bac_time_msg));
    // byte-exact little-endian bac_time_msg
    const U8* raw = this->lastTxData;
    EXPECT_EQ(raw[0], static_cast<U8>(1800000000U & 0xFFU));
    EXPECT_EQ(raw[1], static_cast<U8>((1800000000U >> 8) & 0xFFU));
    EXPECT_EQ(raw[2], static_cast<U8>((1800000000U >> 16) & 0xFFU));
    EXPECT_EQ(raw[3], static_cast<U8>((1800000000U >> 24) & 0xFFU));
    EXPECT_EQ(raw[4], static_cast<U8>(250000U & 0xFFU));
    EXPECT_EQ(raw[5], static_cast<U8>((250000U >> 8) & 0xFFU));
    EXPECT_EQ(raw[6], static_cast<U8>((250000U >> 16) & 0xFFU));
    EXPECT_EQ(raw[7], static_cast<U8>((250000U >> 24) & 0xFFU));
    EXPECT_EQ(raw[8], BAC_TIME_GND);
    EXPECT_EQ(raw[9], 0);

    ASSERT_EVENTS_MCU_TIME_SENT_SIZE(1);
    ASSERT_EVENTS_MCU_TIME_SENT(0, McuNode(McuNode::EPS), 1800000000U);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SET_MCU_TIME, 20, Fw::CmdResponse::OK);
}

void CspBridgeTester ::test_set_mcu_time_below_floor() {
    // SBC clock not NTP/GNSS-set yet: epoch below the shared floor
    this->setTestTime(Fw::Time(1000U, 0U));

    this->sendCmd_SET_MCU_TIME(0, 21, McuNode(McuNode::EPS));
    this->dispatchOne();

    EXPECT_EQ(this->txCalls, 0u);  // nothing put on the bus
    ASSERT_EVENTS_MCU_TIME_SENT_SIZE(0);
    ASSERT_EVENTS_MCU_TIME_SKIPPED_SIZE(1);
    ASSERT_EVENTS_MCU_TIME_SKIPPED(0, 1000U);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SET_MCU_TIME, 21, Fw::CmdResponse::EXECUTION_ERROR);
}

void CspBridgeTester ::test_auto_time_sync() {
    this->setTestTime(Fw::Time(1800000000U, 0U));

    // A node that has never heartbeated is never synced
    this->invoke_to_schedIn(0, 0);
    EXPECT_EQ(this->txCalls, 0u);

    // First heartbeat -> the next tick syncs the node's RTC
    this->injectHeartbeat(BAC_NODE_EPS, 1);
    this->invoke_to_schedIn(0, 0);
    EXPECT_EQ(this->txCalls, 1u);
    EXPECT_EQ(this->lastTxNode, BAC_NODE_EPS);
    EXPECT_EQ(this->lastTxPort, BAC_PORT_TIME);
    ASSERT_EVENTS_MCU_TIME_SENT_SIZE(1);

    // Within the sync interval nothing more is sent
    this->invoke_to_schedIn(0, 0);
    this->invoke_to_schedIn(0, 0);
    EXPECT_EQ(this->txCalls, 1u);
    ASSERT_EVENTS_MCU_TIME_SENT_SIZE(1);
}

void CspBridgeTester ::test_send_mcu_sync() {
    this->sendCmd_SEND_MCU_SYNC(0, 30, McuNode(McuNode::EPS));
    this->dispatchOne();

    EXPECT_EQ(this->txCalls, 1u);
    EXPECT_EQ(this->lastTxNode, BAC_NODE_EPS);
    EXPECT_EQ(this->lastTxPort, BAC_PORT_SYNC);
    EXPECT_EQ(this->lastTxSize, 1u);
    ASSERT_EVENTS_MCU_SYNC_SENT_SIZE(1);
    ASSERT_EVENTS_MCU_SYNC_SENT(0, McuNode(McuNode::EPS));
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SEND_MCU_SYNC, 30, Fw::CmdResponse::OK);
    this->clearHistory();

    // A failed one-way send fails the F Prime command
    this->oneWayResult = Roci::CspStatus::CSP_ERROR;
    this->sendCmd_SEND_MCU_SYNC(0, 31, McuNode(McuNode::EPS));
    this->dispatchOne();
    ASSERT_EVENTS_MCU_SYNC_SENT_SIZE(0);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_SEND_MCU_SYNC, 31, Fw::CmdResponse::EXECUTION_ERROR);
}

void CspBridgeTester ::test_read_mcu_param() {
    // Value read back
    struct bac_param_resp resp;
    std::memset(&resp, 0, sizeof(resp));
    resp.param_id = BAC_PARAM_3V3_UV_MV;
    resp.status = 0;
    resp.value = 3300;
    std::memcpy(this->replyData, &resp, sizeof(resp));
    this->replySize = static_cast<I32>(sizeof(resp));

    this->sendCmd_READ_MCU_PARAM(0, 40, McuNode(McuNode::EPS), McuParamId(McuParamId::UV_3V3_MV));
    this->dispatchOne();

    EXPECT_EQ(this->lastTxNode, BAC_NODE_EPS);
    EXPECT_EQ(this->lastTxPort, BAC_PORT_PARAM);
    EXPECT_EQ(this->lastTxSize, sizeof(struct bac_param_req));
    EXPECT_EQ(this->lastTxData[0], 0x20);
    EXPECT_EQ(this->lastTxData[1], 0x00);
    ASSERT_EVENTS_MCU_PARAM_VALUE_SIZE(1);
    ASSERT_EVENTS_MCU_PARAM_VALUE(0, McuNode(McuNode::EPS), McuParamId(McuParamId::UV_3V3_MV), 3300);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_READ_MCU_PARAM, 40, Fw::CmdResponse::OK);
    this->clearHistory();

    // Unknown parameter: -ENOENT echoed back
    resp.status = -ENOENT;
    resp.value = 0;
    std::memcpy(this->replyData, &resp, sizeof(resp));
    this->sendCmd_READ_MCU_PARAM(0, 41, McuNode(McuNode::EPS), McuParamId(McuParamId::UV_3V3_MV));
    this->dispatchOne();
    ASSERT_EVENTS_MCU_PARAM_READ_FAIL_SIZE(1);
    ASSERT_EVENTS_MCU_PARAM_READ_FAIL(0, McuNode(McuNode::EPS), McuParamId(McuParamId::UV_3V3_MV),
                                      static_cast<I8>(-ENOENT));
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_READ_MCU_PARAM, 41, Fw::CmdResponse::EXECUTION_ERROR);
    this->clearHistory();

    // No reply at all
    this->replySize = -1;
    this->sendCmd_READ_MCU_PARAM(0, 42, McuNode(McuNode::EPS), McuParamId(McuParamId::OT_MC));
    this->dispatchOne();
    ASSERT_EVENTS_MCU_PARAM_NO_REPLY_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CspBridge::OPCODE_READ_MCU_PARAM, 42, Fw::CmdResponse::EXECUTION_ERROR);
}

}  // namespace BacSbc
