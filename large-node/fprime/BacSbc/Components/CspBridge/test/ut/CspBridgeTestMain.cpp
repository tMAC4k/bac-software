// ----------------------------------------------------------------------
// CspBridgeTestMain.cpp
// ----------------------------------------------------------------------

#include "CspBridgeTester.hpp"

TEST(WireFormat, BuildersAndParsers) {
    BacSbc::CspBridgeTester tester;
    tester.test_wire_formats();
}

TEST(Decode, HkPerNodeChannels) {
    BacSbc::CspBridgeTester tester;
    tester.test_hk_decode();
}

TEST(Decode, ShortPackets) {
    BacSbc::CspBridgeTester tester;
    tester.test_short_packets();
}

TEST(Fdir, HeartbeatLossRecovery) {
    BacSbc::CspBridgeTester tester;
    tester.test_heartbeat_loss_recovery();
}

TEST(Uplink, SendMcuCmdOk) {
    BacSbc::CspBridgeTester tester;
    tester.test_send_mcu_cmd_ok();
}

TEST(Uplink, SendMcuCmdRefused) {
    BacSbc::CspBridgeTester tester;
    tester.test_send_mcu_cmd_refused();
}

TEST(Uplink, SendMcuCmdNoReply) {
    BacSbc::CspBridgeTester tester;
    tester.test_send_mcu_cmd_no_reply();
}

TEST(Uplink, SetMcuTimeOk) {
    BacSbc::CspBridgeTester tester;
    tester.test_set_mcu_time_ok();
}

TEST(Uplink, SetMcuTimeBelowFloor) {
    BacSbc::CspBridgeTester tester;
    tester.test_set_mcu_time_below_floor();
}

TEST(Uplink, AutoTimeSync) {
    BacSbc::CspBridgeTester tester;
    tester.test_auto_time_sync();
}

TEST(Uplink, SendMcuSync) {
    BacSbc::CspBridgeTester tester;
    tester.test_send_mcu_sync();
}

TEST(Uplink, ReadMcuParam) {
    BacSbc::CspBridgeTester tester;
    tester.test_read_mcu_param();
}


int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
