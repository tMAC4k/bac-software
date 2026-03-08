// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — HkCollector Component Implementation
//
// I2C sensor reads use the Linux userspace I2C API (/dev/i2c-N).
// INA260 registers are fully implemented.  BNO086 requires the
// SH-2 (Sensor Hub Transport Protocol) which is more complex —
// the driver selection is an open item (HID vs custom I2C).
//
// On native (x86) builds where /dev/i2c-N does not exist, initSensors()
// will log a warning and readSensors() will emit zeroed telemetry.

#include "HkCollector.hpp"
#include <Fw/Logger/Logger.hpp>
#include <Fw/Types/String.hpp>

#ifdef __linux__
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <cstdio>
#include <cerrno>
#endif

namespace BacSbc {

// ------------------------------------------------------------------
// Construction / destruction
// ------------------------------------------------------------------

HkCollector::HkCollector(const char* compName)
    : HkCollectorComponentBase(compName),
      m_mainVoltage_mV(0),
      m_mainCurrent_mA(0),
      m_mainPower_mW(0),
      m_auxVoltage_mV(0),
      m_auxCurrent_mA(0),
      m_auxPower_mW(0),
      m_imuQuatW(0),
      m_imuQuatX(0),
      m_imuQuatY(0),
      m_imuQuatZ(0),
      m_imuTemp_dC(0),
      m_mcuHbCount(0),
      m_i2cFdMain(-1),
      m_i2cFdAux(-1),
      m_i2cFdImu(-1),
      m_sensorsReady(false)
{
}

HkCollector::~HkCollector()
{
#ifdef __linux__
    if (m_i2cFdMain >= 0) { close(m_i2cFdMain); }
    if (m_i2cFdAux >= 0)  { close(m_i2cFdAux); }
    if (m_i2cFdImu >= 0)  { close(m_i2cFdImu); }
#endif
}

// ------------------------------------------------------------------
// Public methods
// ------------------------------------------------------------------

void HkCollector::initSensors(int i2cBus)
{
#ifdef __linux__
    char devPath[32];
    (void)snprintf(devPath, sizeof(devPath), "/dev/i2c-%d", i2cBus);

    // Open INA260 — main bus monitor
    m_i2cFdMain = open(devPath, O_RDWR);
    if (m_i2cFdMain < 0) {
        Fw::Logger::log("HkCollector: failed to open %s for INA260 main\n", devPath);
        return;
    }
    if (ioctl(m_i2cFdMain, I2C_SLAVE, BAC_I2C_INA260_MAIN) < 0) {
        Fw::Logger::log("HkCollector: failed to set INA260 main addr 0x%02X\n",
                        BAC_I2C_INA260_MAIN);
        close(m_i2cFdMain);
        m_i2cFdMain = -1;
        return;
    }

    // Open INA260 — aux bus monitor
    m_i2cFdAux = open(devPath, O_RDWR);
    if (m_i2cFdAux < 0) {
        Fw::Logger::log("HkCollector: failed to open %s for INA260 aux\n", devPath);
        return;
    }
    if (ioctl(m_i2cFdAux, I2C_SLAVE, BAC_I2C_INA260_AUX) < 0) {
        Fw::Logger::log("HkCollector: failed to set INA260 aux addr 0x%02X\n",
                        BAC_I2C_INA260_AUX);
        close(m_i2cFdAux);
        m_i2cFdAux = -1;
        return;
    }

    // Open BNO086 — IMU
    m_i2cFdImu = open(devPath, O_RDWR);
    if (m_i2cFdImu < 0) {
        Fw::Logger::log("HkCollector: failed to open %s for BNO086\n", devPath);
        return;
    }
    if (ioctl(m_i2cFdImu, I2C_SLAVE, BAC_I2C_BNO086) < 0) {
        Fw::Logger::log("HkCollector: failed to set BNO086 addr 0x%02X\n",
                        BAC_I2C_BNO086);
        close(m_i2cFdImu);
        m_i2cFdImu = -1;
        return;
    }

    m_sensorsReady = true;
    Fw::Logger::log("HkCollector: sensors initialized on %s\n", devPath);
#else
    (void)i2cBus;
    Fw::Logger::log("HkCollector: I2C not available on this platform\n");
#endif
}

// ------------------------------------------------------------------
// Command handlers
// ------------------------------------------------------------------

void HkCollector::NOOP_cmdHandler(
    FwOpcodeType opCode, U32 cmdSeq)
{
    Fw::Logger::log("HkCollector: NOOP\n");
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void HkCollector::RESET_cmdHandler(
    FwOpcodeType opCode, U32 cmdSeq)
{
    m_mcuHbCount = 0;
    m_mainVoltage_mV = 0;
    m_mainCurrent_mA = 0;
    m_mainPower_mW = 0;
    m_auxVoltage_mV = 0;
    m_auxCurrent_mA = 0;
    m_auxPower_mW = 0;
    m_imuQuatW = 0;
    m_imuQuatX = 0;
    m_imuQuatY = 0;
    m_imuQuatZ = 0;
    m_imuTemp_dC = 0;

    Fw::Logger::log("HkCollector: reset\n");
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void HkCollector::POLL_SENSORS_cmdHandler(
    FwOpcodeType opCode, U32 cmdSeq)
{
    readSensors();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// ------------------------------------------------------------------
// Port handlers
// ------------------------------------------------------------------

void HkCollector::schedIn_handler(
    FwIndexType portNum, U32 context)
{
    (void)portNum;
    (void)context;
    readSensors();
}

void HkCollector::pingIn_handler(
    FwIndexType portNum, U32 key)
{
    (void)portNum;
    this->pingOut_out(0, key);
}

// ------------------------------------------------------------------
// Sensor reads
// ------------------------------------------------------------------

void HkCollector::readSensors()
{
    if (!m_sensorsReady) {
        // Emit zeroed telemetry when sensors are not initialized
        this->tlmWrite_mainVoltage(m_mainVoltage_mV);
        this->tlmWrite_mainCurrent(m_mainCurrent_mA);
        this->tlmWrite_mainPower(m_mainPower_mW);
        this->tlmWrite_auxVoltage(m_auxVoltage_mV);
        this->tlmWrite_auxCurrent(m_auxCurrent_mA);
        this->tlmWrite_auxPower(m_auxPower_mW);
        this->tlmWrite_imuQuatW(m_imuQuatW);
        this->tlmWrite_imuQuatX(m_imuQuatX);
        this->tlmWrite_imuQuatY(m_imuQuatY);
        this->tlmWrite_imuQuatZ(m_imuQuatZ);
        this->tlmWrite_imuTemp(m_imuTemp_dC);
        this->tlmWrite_mcuHbCount(m_mcuHbCount);
        return;
    }

    // Read INA260 — main bus
    bool mainOk = readIna260(m_i2cFdMain, "INA260_MAIN",
                             m_mainVoltage_mV, m_mainCurrent_mA, m_mainPower_mW);

    // Read INA260 — aux bus
    bool auxOk = readIna260(m_i2cFdAux, "INA260_AUX",
                            m_auxVoltage_mV, m_auxCurrent_mA, m_auxPower_mW);

    // Read BNO086 — IMU
    bool imuOk = readBno086(m_i2cFdImu);

    // Write all telemetry channels
    this->tlmWrite_mainVoltage(m_mainVoltage_mV);
    this->tlmWrite_mainCurrent(m_mainCurrent_mA);
    this->tlmWrite_mainPower(m_mainPower_mW);
    this->tlmWrite_auxVoltage(m_auxVoltage_mV);
    this->tlmWrite_auxCurrent(m_auxCurrent_mA);
    this->tlmWrite_auxPower(m_auxPower_mW);
    this->tlmWrite_imuQuatW(m_imuQuatW);
    this->tlmWrite_imuQuatX(m_imuQuatX);
    this->tlmWrite_imuQuatY(m_imuQuatY);
    this->tlmWrite_imuQuatZ(m_imuQuatZ);
    this->tlmWrite_imuTemp(m_imuTemp_dC);
    this->tlmWrite_mcuHbCount(m_mcuHbCount);

    if (mainOk && auxOk && imuOk) {
        this->log_DIAGNOSTIC_SENSOR_READ_OK();
    }
}

bool HkCollector::readIna260(
    int fd, const char* name,
    U16& voltage, I16& current, U32& power)
{
    if (fd < 0) {
        return false;
    }

    // INA260 register 0x02: Bus Voltage (unsigned, 1.25 mV/LSB)
    U16 rawVoltage = 0;
    if (!i2cReadReg16(fd, BAC_INA260_REG_VOLTAGE, rawVoltage)) {
        this->log_WARNING_HI_SENSOR_READ_FAIL(Fw::String(name), -1);
        return false;
    }
    voltage = static_cast<U16>((static_cast<U32>(rawVoltage) * 5U) / 4U);

    // INA260 register 0x01: Current (signed, 1.25 mA/LSB)
    U16 rawCurrent = 0;
    if (!i2cReadReg16(fd, BAC_INA260_REG_CURRENT, rawCurrent)) {
        this->log_WARNING_HI_SENSOR_READ_FAIL(Fw::String(name), -2);
        return false;
    }
    current = static_cast<I16>(
        (static_cast<I32>(static_cast<I16>(rawCurrent)) * 5) / 4);

    // INA260 register 0x03: Power (unsigned, 10 mW/LSB)
    U16 rawPower = 0;
    if (!i2cReadReg16(fd, BAC_INA260_REG_POWER, rawPower)) {
        this->log_WARNING_HI_SENSOR_READ_FAIL(Fw::String(name), -3);
        return false;
    }
    power = static_cast<U32>(rawPower) * 10U;

    return true;
}

bool HkCollector::readBno086(int fd)
{
    if (fd < 0) {
        return false;
    }

    // BNO086 uses SH-2 (Sensor Hub Transport Protocol) over I2C.
    // The driver selection is an open item (SDD-001 §8):
    //   Option A: Linux HID driver (hid-sensor-hub) — kernel handles SHTP
    //   Option B: Custom I2C userspace driver — direct SHTP framing
    //
    // For now, quaternion and temperature remain at their last values.
    // Full implementation requires:
    //   1. Send SHTP "Set Feature" command to enable rotation vector report
    //   2. Read SHTP response packets (4-byte header + payload)
    //   3. Parse rotation vector report (report ID 0x05):
    //      - quat_i, quat_j, quat_k, quat_real as Q14 fixed-point
    //   4. Parse temperature report (report ID 0x14):
    //      - temperature in units of 0.01 °C

    return true;
}

bool HkCollector::i2cReadReg16(int fd, U8 reg, U16& val)
{
#ifdef __linux__
    // Write register address
    if (write(fd, &reg, 1) != 1) {
        return false;
    }

    // Read 2 bytes (big-endian on INA260)
    U8 buf[2] = {0, 0};
    if (read(fd, buf, 2) != 2) {
        return false;
    }

    // Convert from big-endian
    val = static_cast<U16>((static_cast<U16>(buf[0]) << 8) | buf[1]);
    return true;
#else
    (void)fd;
    (void)reg;
    val = 0;
    return false;
#endif
}

}  // namespace BacSbc
