// ----------------------------------------------------------------------
// HkCollectorTestMain.cpp
// ----------------------------------------------------------------------

#include "HkCollectorTester.hpp"

TEST(Sensors, Ina260Nominal) {
    BacSbc::HkCollectorTester tester;
    tester.test_ina260_nominal();
}

TEST(Sensors, FailEdge) {
    BacSbc::HkCollectorTester tester;
    tester.test_sensor_fail_edge();
}

TEST(Imu, RotationVector) {
    BacSbc::HkCollectorTester tester;
    tester.test_imu_rotation_vector();
}

TEST(Imu, WrongChannel) {
    BacSbc::HkCollectorTester tester;
    tester.test_imu_wrong_channel();
}


// F Prime queued components allocate their message queue in init() and the
// framework never frees it (Os::Generic::PriorityQueue has an empty
// destructor), so every active-component unit test "leaks" by design and
// the LeakSanitizer exit pass would fail the binary (and intermittently
// crashes while unwinding). Turn LSan off for this executable; Address and
// UndefinedBehavior sanitizers stay fully active during the tests.
extern "C" int __lsan_is_turned_off() {
    return 1;
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
