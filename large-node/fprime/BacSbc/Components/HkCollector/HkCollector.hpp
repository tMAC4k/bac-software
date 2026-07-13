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

    //! Read voltage/current/power from an INA260 via the Linux I2C driver.
    //! @param addr  7-bit I2C address
    //! @return I2C_OK on success; outputs are left unchanged on failure
    Drv::I2cStatus readIna260(U8 addr, U16& mV, I16& mA, U32& mW);

    //! Read a 16-bit big-endian register from an I2C slave via writeRead
    //! (write the register pointer, then read 2 bytes with a repeated start).
    Drv::I2cStatus readReg16(U8 addr, U8 reg, U16& raw);

    //! Enable the BNO086 rotation-vector report (SH-2 Set Feature) over SHTP.
    //! Sent as one I2C write on the control channel; retried on later cycles
    //! until it succeeds (m_imuConfigured).
    //! @return I2C_OK if the command packet was written
    Drv::I2cStatus configureImu();

    //! Pull the latest BNO086 rotation-vector report over SHTP and update the
    //! imuQuat* members. Drains the sensor FIFO (up to a small cap) so the freshest
    //! quaternion wins; the BNO086 SH-2 firmware has no temperature report, so
    //! imuTemp is left reserved (see #86).
    //! @return I2C_OK if a rotation-vector report was decoded this cycle
    Drv::I2cStatus readImu();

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

    // True once the BNO086 rotation-vector feature has been enabled over SHTP.
    bool m_imuConfigured;
    // Outbound SHTP sequence number for the BNO086 control channel.
    U8 m_imuSeq;

    // MCU heartbeat tracking
    U32 m_mcuHbCount;

    // True while the power monitors were readable on the last cycle. Used to log
    // a read failure only on the OK->FAIL edge (avoids 1 Hz warning spam when the
    // bus or sensors are absent, e.g. on the dev board / native host).
    bool m_sensorsReady;
};

}  // namespace BacSbc

#endif
