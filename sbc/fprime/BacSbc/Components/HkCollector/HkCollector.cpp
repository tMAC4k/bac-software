// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — HkCollector Component Implementation
//
// This is a scaffold.  Sensor reads will be implemented once the CM5
// carrier board hardware is available with I2C sensors connected.
//
// Sensors:
//   - INA260 x2 (main 5V rail, aux 3V3 rail) — I2C
//   - BNO086 IMU (orientation quaternion, temperature) — I2C

#include "HkCollector.hpp"
#include <Fw/Logger/Logger.hpp>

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
      m_i2cFdImu(-1)
{
}

HkCollector::~HkCollector()
{
    // TODO: Close I2C file descriptors if open
}

// ------------------------------------------------------------------
// Public methods
// ------------------------------------------------------------------

void HkCollector::initSensors(int i2cBus)
{
    // TODO: Open I2C file descriptors for INA260 and BNO086.
    //
    //   char devPath[32];
    //   snprintf(devPath, sizeof(devPath), "/dev/i2c-%d", i2cBus);
    //
    //   m_i2cFdMain = open(devPath, O_RDWR);
    //   ioctl(m_i2cFdMain, I2C_SLAVE, INA260_MAIN_ADDR);
    //
    //   m_i2cFdAux = open(devPath, O_RDWR);
    //   ioctl(m_i2cFdAux, I2C_SLAVE, INA260_AUX_ADDR);
    //
    //   m_i2cFdImu = open(devPath, O_RDWR);
    //   ioctl(m_i2cFdImu, I2C_SLAVE, BNO086_ADDR);

    Fw::Logger::log("HkCollector: sensors initialized (i2c bus %d)\n", i2cBus);
}

// ------------------------------------------------------------------
// Command handlers
// ------------------------------------------------------------------

void HkCollector::NOOP_cmdHandler(
    FwOpcodeType opCode,
    U32 cmdSeq)
{
    Fw::Logger::log("HkCollector: NOOP received\n");
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void HkCollector::RESET_cmdHandler(
    FwOpcodeType opCode,
    U32 cmdSeq)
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

    Fw::Logger::log("HkCollector: counters and readings reset\n");
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void HkCollector::POLL_SENSORS_cmdHandler(
    FwOpcodeType opCode,
    U32 cmdSeq)
{
    this->readSensors();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// ------------------------------------------------------------------
// Port handlers
// ------------------------------------------------------------------

void HkCollector::schedIn_handler(
    FwIndexType portNum,
    U32 context)
{
    this->readSensors();
}

// ------------------------------------------------------------------
// Internal helpers
// ------------------------------------------------------------------

void HkCollector::readSensors()
{
    // TODO: Read INA260 x2 via I2C (voltage, current, power registers)
    // TODO: Read BNO086 via I2C (rotation vector report, temperature)
    //
    // For now, all sensor fields remain zeroed.

    // Write telemetry channels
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

    this->log_DIAGNOSTIC_SENSOR_READ_OK();
}

}  // namespace BacSbc
