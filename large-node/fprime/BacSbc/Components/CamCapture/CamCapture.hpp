// ======================================================================
// \title  CamCapture.hpp
// \author nate
// \brief  hpp file for CamCapture component implementation class
// ======================================================================

#ifndef BacSbc_CamCapture_HPP
#define BacSbc_CamCapture_HPP

#include "BacSbc/Components/CamCapture/CamCaptureComponentAc.hpp"

namespace BacSbc {

class CamCapture final : public CamCaptureComponentBase {
  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct CamCapture object
    CamCapture(const char* const compName  //!< The component name
    );

    //! Destroy CamCapture object
    ~CamCapture();

    //! Initialize libcamera, enumerate cameras, create storage directory.
    //! @param storageDir  path for image storage (e.g. "/cf/images")
    void configure(const char* storageDir);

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

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command CAPTURE
    //!
    //! Trigger a single image capture.
    //! @param camId  Camera to capture from (0 = primary, 1 = secondary)
    void CAPTURE_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                            U32 cmdSeq,           //!< The command sequence number
                            Camera camId          //!< Camera ID (0 = payload, 1 = star tracker)
                            ) override;

    //! Handler implementation for command SET_CAMERA
    //!
    //! Select the active camera for scheduled captures.
    //! @param camId  Camera to use for rate-group-triggered captures
    void SET_CAMERA_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                               U32 cmdSeq,           //!< The command sequence number
                               Camera camId          //!< Camera ID (0 = payload, 1 = star tracker)
                               ) override;

    // ------------------------------------------------------------------
    // Internal helpers
    // ------------------------------------------------------------------

    //! Capture a single image from the specified camera.
    //! @param camId  camera ID (0 or 1)
    void doCapture(Camera camId);

    // ------------------------------------------------------------------
    // State
    // ------------------------------------------------------------------

    U32 m_captureCount;     //!< Total images captured
    U32 m_lastCaptureTime;  //!< Epoch seconds of last capture
    U32 m_lastFileSize;     //!< Size of last captured image (bytes)
    Camera m_activeCam;     //!< Camera used for scheduled captures
    U32 m_seqNum;           //!< Monotonic image sequence number

    char m_storageDir[FileNameStringSize];  //!< Image storage path
    bool m_camerasReady;                    //!< libcamera init success flag
};

}  // namespace BacSbc

#endif
