// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — CamCapture Component Header
//
// Manages dual CSI cameras on the CM5 carrier board via libcamera.
//   CAM0 — primary payload camera
//   CAM1 — secondary / star tracker camera

#ifndef BAC_SBC_CAM_CAPTURE_HPP
#define BAC_SBC_CAM_CAPTURE_HPP

#include "BacSbc/Components/CamCapture/CamCaptureComponentAc.hpp"

namespace BacSbc {

class CamCapture final : public CamCaptureComponentBase {
  public:
    /// Construct CamCapture component.
    /// @param compName  component instance name
    CamCapture(const char* compName);

    /// Destroy CamCapture component.
    ~CamCapture();

    /// Initialize libcamera and enumerate available cameras.
    void initCameras();

    /// Camera IDs
    static constexpr U8 CAM_PRIMARY   = 0;  ///< Payload camera
    static constexpr U8 CAM_SECONDARY = 1;  ///< Star tracker / secondary

  private:
    // ------------------------------------------------------------------
    // Command handlers
    // ------------------------------------------------------------------

    void CAPTURE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 camId) override;
    void SET_CAMERA_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 camId) override;

    // ------------------------------------------------------------------
    // Port handlers
    // ------------------------------------------------------------------

    /// Called by a 0.1 Hz rate group for periodic captures.
    void schedIn_handler(FwIndexType portNum, U32 context) override;

    // ------------------------------------------------------------------
    // Internal helpers
    // ------------------------------------------------------------------

    /// Capture a single image from the specified camera.
    /// @param camId  camera ID (0 or 1)
    void doCapture(U8 camId);

    // ------------------------------------------------------------------
    // State
    // ------------------------------------------------------------------

    U32 m_captureCount;     ///< Total images captured
    U32 m_lastCaptureTime;  ///< Mission elapsed seconds of last capture
    U32 m_lastFileSize;     ///< Size of last captured image (bytes)
    U8  m_activeCam;        ///< Camera used for scheduled captures
    U32 m_seqNum;           ///< Monotonic image sequence number
};

}  // namespace BacSbc

#endif  // BAC_SBC_CAM_CAPTURE_HPP
