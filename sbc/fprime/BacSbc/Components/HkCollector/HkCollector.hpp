// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — HkCollector Component Header
//
// Collects housekeeping telemetry from local I2C sensors (INA260, BNO086)
// and MCU heartbeats forwarded by CspBridge.

#ifndef BAC_SBC_HK_COLLECTOR_HPP
#define BAC_SBC_HK_COLLECTOR_HPP

#include "BacSbc/Components/HkCollector/HkCollectorComponentAc.hpp"

extern "C" {
#include <bac/node_ids.h>
#include <bac/msg_defs.h>
}

namespace BacSbc {

class HkCollector final : public HkCollectorComponentBase {
  public:
    /// Construct HkCollector component.
    /// @param compName  component instance name
    HkCollector(const char* compName);

    /// Destroy HkCollector component.
    ~HkCollector();

    /// Open I2C file descriptors for the sensors.
    /// @param i2cBus  I2C bus number (e.g. 1 for /dev/i2c-1)
    void initSensors(int i2cBus);

  private:
    // ------------------------------------------------------------------
    // Command handlers
    // ------------------------------------------------------------------

    void NOOP_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;
    void RESET_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;
    void POLL_SENSORS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;

    // ------------------------------------------------------------------
    // Port handlers
    // ------------------------------------------------------------------

    /// Called by the 1 Hz rate group.
    void schedIn_handler(FwIndexType portNum, U32 context) override;

    // ------------------------------------------------------------------
    // Internal helpers
    // ------------------------------------------------------------------

    /// Read all local I2C sensors and write telemetry.
    void readSensors();

    // ------------------------------------------------------------------
    // State
    // ------------------------------------------------------------------

    // INA260 — main rail (5V_MAIN)
    U16 m_mainVoltage_mV;
    I16 m_mainCurrent_mA;
    U32 m_mainPower_mW;

    // INA260 — aux rail (3V3_AUX)
    U16 m_auxVoltage_mV;
    I16 m_auxCurrent_mA;
    U32 m_auxPower_mW;

    // BNO086 IMU
    I16 m_imuQuatW;
    I16 m_imuQuatX;
    I16 m_imuQuatY;
    I16 m_imuQuatZ;
    I16 m_imuTemp_dC;

    // MCU heartbeat tracking
    U32 m_mcuHbCount;

    // I2C file descriptors (-1 = not open)
    int m_i2cFdMain;
    int m_i2cFdAux;
    int m_i2cFdImu;
};

}  // namespace BacSbc

#endif  // BAC_SBC_HK_COLLECTOR_HPP
