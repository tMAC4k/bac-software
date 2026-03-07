// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — CamCapture Component Header
//
// Manages dual CSI cameras on the CM5 carrier board via libcamera.
//   CAM0 — primary payload camera
//   CAM1 — secondary / star tracker camera
//
// Images are stored as RAW frames in /cf/images/ with timestamp-based
// filenames for unique identification and downlink ordering.

#ifndef BAC_SBC_CAM_CAPTURE_HPP
#define BAC_SBC_CAM_CAPTURE_HPP

#include "BacSbc/Components/CamCapture/CamCaptureComponentAc.hpp"

namespace BacSbc {

class CamCapture final : public CamCaptureComponentBase {
  public:
    /// Camera IDs
    static constexpr U8 CAM_PRIMARY   = 0;  ///< Payload camera (CSI-2 cam0)
    static constexpr U8 CAM_SECONDARY = 1;  ///< Star tracker (CSI-2 cam1)
    static constexpr U8 CAM_COUNT     = 2;  ///< Total cameras

    /// Maximum filename length for image paths.
    static constexpr U32 MAX_FILENAME_LEN = 64;

    /// Construct CamCapture component.
    /// @param compName  component instance name
    CamCapture(const char* compName);

    /// Destroy CamCapture component — releases libcamera resources.
    ~CamCapture();

    /// Initialize libcamera, enumerate cameras, create storage directory.
    /// @param storageDir  path for image storage (e.g. "/cf/images")
    void initCameras(const char* storageDir);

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

    /// Handle health ping.
    void pingIn_handler(FwIndexType portNum, U32 key) override;

    // ------------------------------------------------------------------
    // Internal helpers
    // ------------------------------------------------------------------

    /// Capture a single image from the specified camera.
    /// @param camId  camera ID (0 or 1)
    void doCapture(U8 camId);

    /// Build a filename for the next image.
    /// Format: <storageDir>/cam<camId>_<epoch>_<seq>.raw
    /// @param camId   camera ID
    /// @param buf     output buffer
    /// @param bufLen  buffer length
    void buildFilename(U8 camId, char* buf, U32 bufLen);

    /// Ensure the storage directory exists (creates if needed).
    /// @return true if directory exists or was created
    bool ensureStorageDir();

    // ------------------------------------------------------------------
    // State
    // ------------------------------------------------------------------

    U32 m_captureCount;     ///< Total images captured
    U32 m_lastCaptureTime;  ///< Epoch seconds of last capture
    U32 m_lastFileSize;     ///< Size of last captured image (bytes)
    U8  m_activeCam;        ///< Camera used for scheduled captures
    U32 m_seqNum;           ///< Monotonic image sequence number

    char m_storageDir[MAX_FILENAME_LEN];  ///< Image storage path
    bool m_camerasReady;    ///< libcamera init success flag
};

}  // namespace BacSbc

#endif  // BAC_SBC_CAM_CAPTURE_HPP
