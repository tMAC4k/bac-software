// ======================================================================
// \title  HkCollector.cpp
// \author nate
// \brief  cpp file for HkCollector component implementation class
// ======================================================================

#include "HkCollector.hpp"
#include <Fw/Buffer/Buffer.hpp>
#include <Fw/Types/String.hpp>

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
      m_sensorsReady(true) {}

// ------------------------------------------------------------------
// Sensor reads
// ------------------------------------------------------------------

void HkCollector::readSensors() {
    // --- Power monitors: INA260 main + aux, via the Linux I2C driver ---
    const Drv::I2cStatus mainStatus =
        this->readIna260(BAC_I2C_INA260_MAIN, m_mainVoltage_mV, m_mainCurrent_mA, m_mainPower_mW);
    const Drv::I2cStatus auxStatus =
        this->readIna260(BAC_I2C_INA260_AUX, m_auxVoltage_mV, m_auxCurrent_mA, m_auxPower_mW);
    const bool ok = (mainStatus == Drv::I2cStatus::I2C_OK) && (auxStatus == Drv::I2cStatus::I2C_OK);

    // --- IMU: BNO086 quaternion + temperature ---
    // TODO(#86): read the BNO086 via the CEVA SH-2 driver. The v1r1 carrier has a
    // documented I2C clock-stretching issue and the part moves to SPI/UART, so the
    // SH-2 reader lands as a follow-up; until then the IMU channels publish zero.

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

    if (ok) {
        this->log_DIAGNOSTIC_SENSOR_READ_OK();
    } else if (m_sensorsReady) {
        // Log once on the OK->FAIL edge, with the actual I2C status code.
        if (mainStatus != Drv::I2cStatus::I2C_OK) {
            this->log_WARNING_HI_SENSOR_READ_FAIL(Fw::String("INA260 main"), static_cast<I32>(mainStatus.e));
        }
        if (auxStatus != Drv::I2cStatus::I2C_OK) {
            this->log_WARNING_HI_SENSOR_READ_FAIL(Fw::String("INA260 aux"), static_cast<I32>(auxStatus.e));
        }
    }
    m_sensorsReady = ok;
}

// ------------------------------------------------------------------
// I2C sensor helpers
// ------------------------------------------------------------------

Drv::I2cStatus HkCollector::readReg16(U8 addr, U8 reg, U16& raw) {
    if (!this->isConnected_i2cWriteRead_OutputPort(0)) {
        return Drv::I2cStatus::I2C_OPEN_ERR;
    }
    U8 wbuf[1] = {reg};
    U8 rbuf[2] = {0, 0};
    Fw::Buffer writeBuffer(wbuf, static_cast<FwSizeType>(sizeof(wbuf)));
    Fw::Buffer readBuffer(rbuf, static_cast<FwSizeType>(sizeof(rbuf)));
    const Drv::I2cStatus status = this->i2cWriteRead_out(0, static_cast<U32>(addr), writeBuffer, readBuffer);
    if (status == Drv::I2cStatus::I2C_OK) {
        raw = static_cast<U16>((static_cast<U16>(rbuf[0]) << 8) | rbuf[1]);
    }
    return status;
}

Drv::I2cStatus HkCollector::readIna260(U8 addr, U16& mV, I16& mA, U32& mW) {
    // INA260: reg 0x02 bus voltage (1.25 mV/LSB), 0x01 current (signed,
    // 1.25 mA/LSB), 0x03 power (10 mW/LSB).
    U16 vRaw = 0;
    U16 cRaw = 0;
    U16 pRaw = 0;
    Drv::I2cStatus status;
    status = this->readReg16(addr, 0x02, vRaw);
    if (status != Drv::I2cStatus::I2C_OK) {
        return status;
    }
    status = this->readReg16(addr, 0x01, cRaw);
    if (status != Drv::I2cStatus::I2C_OK) {
        return status;
    }
    status = this->readReg16(addr, 0x03, pRaw);
    if (status != Drv::I2cStatus::I2C_OK) {
        return status;
    }
    mV = static_cast<U16>((static_cast<U32>(vRaw) * 125u) / 100u);
    mA = static_cast<I16>((static_cast<I32>(static_cast<I16>(cRaw)) * 125) / 100);
    mW = static_cast<U32>(pRaw) * 10u;
    return Drv::I2cStatus::I2C_OK;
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
