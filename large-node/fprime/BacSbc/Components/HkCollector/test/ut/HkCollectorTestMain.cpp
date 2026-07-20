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


int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
