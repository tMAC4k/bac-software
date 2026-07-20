// ======================================================================
// \title  HkCollectorTester.cpp
// \brief  cpp file for HkCollector unit tests
// ======================================================================

#include "HkCollectorTester.hpp"

#include <cstring>

namespace BacSbc {

// SHTP constants mirrored from HkCollector.cpp (CEVA SH-2 reference manual).
static constexpr U8 UT_SHTP_CH_CONTROL = 2;
static constexpr U8 UT_SHTP_CH_REPORTS = 3;
static constexpr U8 UT_SH2_BASE_TIMESTAMP = 0xFB;
static constexpr U8 UT_SH2_REPORT_ROT_VECTOR = 0x05;

HkCollectorTester ::HkCollectorTester()
    : HkCollectorGTestBase("Tester", HkCollectorTester::MAX_HISTORY_SIZE), component("HkCollector") {
    this->initComponents();
    this->connectPorts();
}

HkCollectorTester ::~HkCollectorTester() {}

// Out-of-line definitions: the gtest assertion macros bind these by const
// reference (ODR-use), which C++14 in-class constexpr members do not satisfy.
constexpr U32 HkCollectorTester::IMU_FRAMES_MAX;
constexpr U32 HkCollectorTester::IMU_FRAME_SIZE;

// ----------------------------------------------------------------------
// Simulated I2C bus
// ----------------------------------------------------------------------

Drv::I2cStatus HkCollectorTester ::from_i2cWriteRead_handler(FwIndexType portNum,
                                                             U32 addr,
                                                             Fw::Buffer& writeBuffer,
                                                             Fw::Buffer& readBuffer) {
    Ina260Sim* sim = nullptr;
    if (addr == BAC_I2C_INA260_MAIN) {
        sim = &m_mainIna;
    } else if (addr == BAC_I2C_INA260_AUX) {
        sim = &m_auxIna;
    }
    if ((sim == nullptr) || !sim->ok) {
        return Drv::I2cStatus::I2C_READ_ERR;
    }
    EXPECT_GE(writeBuffer.getSize(), 1u);
    EXPECT_GE(readBuffer.getSize(), 2u);
    const U8 reg = writeBuffer.getData()[0];
    EXPECT_LT(reg, 4) << "unexpected INA260 register " << static_cast<int>(reg);
    const U16 raw = sim->regs[reg & 0x3];
    // INA260 registers read back big-endian
    readBuffer.getData()[0] = static_cast<U8>(raw >> 8);
    readBuffer.getData()[1] = static_cast<U8>(raw & 0xFFU);
    return Drv::I2cStatus::I2C_OK;
}

Drv::I2cStatus HkCollectorTester ::from_i2cWrite_handler(FwIndexType portNum, U32 addr, Fw::Buffer& serBuffer) {
    EXPECT_EQ(addr, static_cast<U32>(BAC_I2C_BNO086));
    return m_imuWriteOk ? Drv::I2cStatus(Drv::I2cStatus::I2C_OK) : Drv::I2cStatus(Drv::I2cStatus::I2C_WRITE_ERR);
}

Drv::I2cStatus HkCollectorTester ::from_i2cRead_handler(FwIndexType portNum, U32 addr, Fw::Buffer& serBuffer) {
    EXPECT_EQ(addr, static_cast<U32>(BAC_I2C_BNO086));
    if (!m_imuReadOk) {
        return Drv::I2cStatus::I2C_READ_ERR;
    }
    std::memset(serBuffer.getData(), 0, serBuffer.getSize());
    if (m_imuFrameNext < m_imuFrameCount) {
        const U32 len =
            (m_imuFrameLen[m_imuFrameNext] < serBuffer.getSize()) ? m_imuFrameLen[m_imuFrameNext]
                                                                  : static_cast<U32>(serBuffer.getSize());
        std::memcpy(serBuffer.getData(), m_imuFrames[m_imuFrameNext], len);
        m_imuFrameNext++;
    }
    // A zeroed buffer decodes as SHTP length 0: sensor FIFO empty.
    return Drv::I2cStatus::I2C_OK;
}

void HkCollectorTester ::queueImuFrame(const U8* frame, U32 len) {
    ASSERT_LT(m_imuFrameCount, IMU_FRAMES_MAX);
    ASSERT_LE(len, IMU_FRAME_SIZE);
    std::memcpy(m_imuFrames[m_imuFrameCount], frame, len);
    m_imuFrameLen[m_imuFrameCount] = len;
    m_imuFrameCount++;
}

void HkCollectorTester ::queueRotationVector(I16 x, I16 y, I16 z, I16 w) {
    // SHTP frame: 4-byte header, Base Timestamp Reference (0xFB + 4), then the
    // Rotation Vector input report (ID, seq, status, delay, i/j/k/real as
    // little-endian Q14 int16, 2-byte accuracy).
    U8 frame[23] = {0};
    frame[0] = sizeof(frame);  // length LSB (includes header)
    frame[1] = 0;              // length MSB
    frame[2] = UT_SHTP_CH_REPORTS;
    frame[3] = 1;  // sequence
    frame[4] = UT_SH2_BASE_TIMESTAMP;
    // frame[5..8]: timestamp delta, irrelevant here
    frame[9] = UT_SH2_REPORT_ROT_VECTOR;
    // frame[10..12]: report seq/status/delay
    frame[13] = static_cast<U8>(static_cast<U16>(x) & 0xFFU);
    frame[14] = static_cast<U8>(static_cast<U16>(x) >> 8);
    frame[15] = static_cast<U8>(static_cast<U16>(y) & 0xFFU);
    frame[16] = static_cast<U8>(static_cast<U16>(y) >> 8);
    frame[17] = static_cast<U8>(static_cast<U16>(z) & 0xFFU);
    frame[18] = static_cast<U8>(static_cast<U16>(z) >> 8);
    frame[19] = static_cast<U8>(static_cast<U16>(w) & 0xFFU);
    frame[20] = static_cast<U8>(static_cast<U16>(w) >> 8);
    this->queueImuFrame(frame, sizeof(frame));
}

void HkCollectorTester ::primeInaRegisters() {
    // reg 0x01 current (1.25 mA/LSB, signed), 0x02 bus voltage (1.25 mV/LSB),
    // 0x03 power (10 mW/LSB)
    m_mainIna.regs[0x02] = 4000;                       // -> 5000 mV
    m_mainIna.regs[0x01] = static_cast<U16>(-10);      // -> -12 mA
    m_mainIna.regs[0x03] = 100;                        // -> 1000 mW
    m_auxIna.regs[0x02] = 2640;                        // -> 3300 mV
    m_auxIna.regs[0x01] = 50;                          // -> 62 mA
    m_auxIna.regs[0x03] = 16;                          // -> 160 mW
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void HkCollectorTester ::test_ina260_nominal() {
    this->primeInaRegisters();
    this->queueRotationVector(1000, -2000, 3000, 16384);

    this->invoke_to_schedIn(0, 0);

    ASSERT_TLM_mainVoltage(0, 5000);
    ASSERT_TLM_mainCurrent(0, -12);
    ASSERT_TLM_mainPower(0, 1000);
    ASSERT_TLM_auxVoltage(0, 3300);
    ASSERT_TLM_auxCurrent(0, 62);
    ASSERT_TLM_auxPower(0, 160);
    ASSERT_EVENTS_SENSOR_READ_FAIL_SIZE(0);
    ASSERT_EVENTS_SENSOR_READ_OK_SIZE(1);
}

void HkCollectorTester ::test_sensor_fail_edge() {
    this->primeInaRegisters();

    // Cycle 1: aux monitor fails -> one edge event naming the sensor
    m_auxIna.ok = false;
    this->queueRotationVector(1, 2, 3, 4);
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SENSOR_READ_FAIL_SIZE(1);
    ASSERT_EVENTS_SENSOR_READ_FAIL(0, "INA260 aux", static_cast<I32>(Drv::I2cStatus::I2C_READ_ERR));
    // main channel still updated on the failing cycle
    ASSERT_TLM_mainVoltage(0, 5000);
    this->clearHistory();

    // Cycle 2: still failing -> stays quiet (edge-triggered, no 1 Hz spam)
    m_imuFrameNext = 0;  // replay the queued rotation vector
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SENSOR_READ_FAIL_SIZE(0);
    ASSERT_EVENTS_SENSOR_READ_OK_SIZE(0);
    this->clearHistory();

    // Cycle 3: recovery -> the OK diagnostic returns
    m_auxIna.ok = true;
    m_imuFrameNext = 0;
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SENSOR_READ_FAIL_SIZE(0);
    ASSERT_EVENTS_SENSOR_READ_OK_SIZE(1);
    ASSERT_TLM_auxVoltage(0, 3300);
}

void HkCollectorTester ::test_imu_rotation_vector() {
    this->primeInaRegisters();
    // Two queued reports: the drain must keep the newest one
    this->queueRotationVector(11, 22, 33, 44);
    this->queueRotationVector(1234, -1234, 4321, 16384);

    this->invoke_to_schedIn(0, 0);

    ASSERT_TLM_imuQuatX(0, 1234);
    ASSERT_TLM_imuQuatY(0, -1234);
    ASSERT_TLM_imuQuatZ(0, 4321);
    ASSERT_TLM_imuQuatW(0, 16384);
    ASSERT_EVENTS_SENSOR_READ_OK_SIZE(1);
}

void HkCollectorTester ::test_imu_wrong_channel() {
    this->primeInaRegisters();

    // Only control-channel traffic queued: no rotation vector this cycle
    U8 frame[20] = {0};
    frame[0] = sizeof(frame);
    frame[1] = 0;
    frame[2] = UT_SHTP_CH_CONTROL;
    frame[3] = 7;
    this->queueImuFrame(frame, sizeof(frame));

    this->invoke_to_schedIn(0, 0);

    // The IMU miss surfaces on the edge event and the quaternion stays put
    ASSERT_EVENTS_SENSOR_READ_FAIL_SIZE(1);
    ASSERT_EVENTS_SENSOR_READ_FAIL(0, "BNO086", static_cast<I32>(Drv::I2cStatus::I2C_READ_ERR));
    ASSERT_TLM_imuQuatX(0, 0);
    ASSERT_TLM_imuQuatW(0, 0);
    // Power telemetry is unaffected by the IMU miss
    ASSERT_TLM_mainVoltage(0, 5000);
}

}  // namespace BacSbc
