// ======================================================================
// \title  HkCollector.cpp
// \author nate
// \brief  cpp file for HkCollector component implementation class
// ======================================================================

#include "HkCollector.hpp"
#include <Fw/Logger/Logger.hpp>
#include <Fw/Types/String.hpp>

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace BacSbc {

// ------------------------------------------------------------------
// Component construction and destruction
// ------------------------------------------------------------------

HkCollector ::HkCollector(const char* compName)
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
      m_sensorsReady(false),
      m_i2cFd(-1) {}

HkCollector ::~HkCollector() {
    if (m_i2cFd >= 0) {
        (void)::close(m_i2cFd);
        m_i2cFd = -1;
    }
}

void HkCollector ::configure(int i2cBus) {
    char path[16];
    (void)std::snprintf(path, sizeof(path), "/dev/i2c-%d", i2cBus);
    m_i2cFd = ::open(path, O_RDWR);
    if (m_i2cFd < 0) {
        // No bus (e.g. native host build): stay in zeroed-telemetry mode.
        Fw::Logger::log("[HkCollector] cannot open %s (errno %d); sensors disabled\n", path, errno);
        m_sensorsReady = false;
        return;
    }
    m_sensorsReady = true;
}

// ------------------------------------------------------------------
// Sensor reads
// ------------------------------------------------------------------

void HkCollector::readSensors() {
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

    // --- Power monitors: INA260 main + aux, direct I2C register reads ---
    const bool mainOk = this->readIna260(BAC_I2C_INA260_MAIN, m_mainVoltage_mV, m_mainCurrent_mA, m_mainPower_mW);
    if (!mainOk) {
        this->log_WARNING_HI_SENSOR_READ_FAIL(Fw::String("INA260 main"), static_cast<I32>(errno));
    }
    const bool auxOk = this->readIna260(BAC_I2C_INA260_AUX, m_auxVoltage_mV, m_auxCurrent_mA, m_auxPower_mW);
    if (!auxOk) {
        this->log_WARNING_HI_SENSOR_READ_FAIL(Fw::String("INA260 aux"), static_cast<I32>(errno));
    }

    // --- IMU: BNO086 quaternion + temperature ---
    // TODO(#86): read the BNO086 via the CEVA SH-2 driver over /dev/i2c. The v1r1
    // carrier has a documented I2C clock-stretching issue and v2r1 moves the part
    // to SPI/UART, so the SH-2 reader lands as a follow-up; until then the IMU
    // channels publish zero.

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

    if (mainOk && auxOk) {
        this->log_DIAGNOSTIC_SENSOR_READ_OK();
    }
}

// ------------------------------------------------------------------
// I2C sensor helpers
// ------------------------------------------------------------------

bool HkCollector::readReg16(U8 reg, U16& raw) {
    if (::write(m_i2cFd, &reg, 1) != 1) {
        return false;
    }
    U8 buf[2] = {0, 0};
    if (::read(m_i2cFd, buf, sizeof(buf)) != static_cast<ssize_t>(sizeof(buf))) {
        return false;
    }
    raw = static_cast<U16>((static_cast<U16>(buf[0]) << 8) | buf[1]);
    return true;
}

bool HkCollector::readIna260(U8 addr, U16& mV, I16& mA, U32& mW) {
    if (m_i2cFd < 0) {
        return false;
    }
    if (::ioctl(m_i2cFd, I2C_SLAVE, static_cast<unsigned long>(addr)) < 0) {
        return false;
    }
    // INA260: reg 0x02 bus voltage (1.25 mV/LSB), 0x01 current (signed,
    // 1.25 mA/LSB), 0x03 power (10 mW/LSB).
    U16 vRaw = 0;
    U16 cRaw = 0;
    U16 pRaw = 0;
    if (!this->readReg16(0x02, vRaw) || !this->readReg16(0x01, cRaw) || !this->readReg16(0x03, pRaw)) {
        return false;
    }
    mV = static_cast<U16>((static_cast<U32>(vRaw) * 125u) / 100u);
    mA = static_cast<I16>((static_cast<I32>(static_cast<I16>(cRaw)) * 125) / 100);
    mW = static_cast<U32>(pRaw) * 10u;
    return true;
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void HkCollector ::schedIn_handler(FwIndexType portNum, U32 context) {
    this->readSensors();
}

void HkCollector ::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(0, key);
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void HkCollector ::RESET_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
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

    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void HkCollector ::POLL_SENSORS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    this->readSensors();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace BacSbc
