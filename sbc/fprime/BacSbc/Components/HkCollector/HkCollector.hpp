// ======================================================================
// \title  HkCollector.hpp
// \author nate
// \brief  hpp file for HkCollector component implementation class
// ======================================================================

#ifndef BacSbc_HkCollector_HPP
#define BacSbc_HkCollector_HPP

#include "BacSbc/Components/HkCollector/HkCollectorComponentAc.hpp"

extern "C" {
#include <bac/i2c_addrs.h>
#include <bac/msg_defs.h>
#include <bac/node_ids.h>
}

namespace BacSbc {

class HkCollector final : public HkCollectorComponentBase {
  public:
    //! Construct HkCollector component.
    //! @param compName  component instance name
    HkCollector(const char* compName);

    //! Destroy HkCollector component — closes I2C file descriptors.
    ~HkCollector();

    //! Open I2C file descriptors for the sensors.
    //! @param i2cBus  I2C bus number (e.g. 1 for /dev/i2c-1)
    void configure(int i2cBus);

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for schedIn
    //!
    //! Scheduler input
    void schedIn_handler(FwIndexType portNum,  //!< The port number
                         U32 context           //!< The call order
                         ) override;

    //! Handler implementation for pingIn
    //!
    //! Health ping input
    void pingIn_handler(FwIndexType portNum,  //!< The port number
                        U32 key               //!< The key value
                        ) override;

    //! Read all local I2C sensors and write telemetry.
    void readSensors();

    //! Read voltage/current/power from an INA260 over direct I2C.
    //! @param addr  7-bit I2C address
    //! @return true on success; outputs are left unchanged on failure
    bool readIna260(U8 addr, U16& mV, I16& mA, U32& mW);

    //! Read a 16-bit big-endian register from the current I2C slave.
    bool readReg16(U8 reg, U16& raw);

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command RESET_COUNTERS
    //!
    //! Reset all HK counters to zero.
    void RESET_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                          U32 cmdSeq            //!< The command sequence number
                          ) override;

    //! Handler implementation for command RESET_COUNTERS
    //!
    //! Force an immediate sensor poll (outside normal rate group).
    void POLL_SENSORS_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                 U32 cmdSeq            //!< The command sequence number
                                 ) override;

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

    // Sensors initialized flag (power monitors reachable on the I2C bus)
    bool m_sensorsReady;

    // File descriptor for /dev/i2c-<bus>, or -1 if not open
    int m_i2cFd;
};

}  // namespace BacSbc

#endif
