// ======================================================================
// \title  HkCollector.cpp
// \author nate
// \brief  cpp file for HkCollector component implementation class
// ======================================================================

#include "HkCollector.hpp"
#include <Fw/Logger/Logger.hpp>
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
      m_sensorsReady(false) {}

HkCollector ::~HkCollector() {}

void HkCollector ::configure(int i2cBus) {
    // TODO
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

    // TODO: Read sensors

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

    // if (mainOk && auxOk && imuOk) {
    //     this->log_DIAGNOSTIC_SENSOR_READ_OK();
    // }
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
