// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — CamCapture Component Implementation
//
// This is a scaffold.  The libcamera integration will be implemented
// once the Yocto image for the CM5 is ready and CSI cameras are connected.
//
// Cameras:
//   CAM0 — primary payload camera (CSI-2)
//   CAM1 — secondary / star tracker camera (CSI-2)

#include "CamCapture.hpp"
#include <Fw/Logger/Logger.hpp>

namespace BacSbc {

// ------------------------------------------------------------------
// Construction / destruction
// ------------------------------------------------------------------

CamCapture::CamCapture(const char* compName)
    : CamCaptureComponentBase(compName),
      m_captureCount(0),
      m_lastCaptureTime(0),
      m_lastFileSize(0),
      m_activeCam(CAM_PRIMARY),
      m_seqNum(0)
{
}

CamCapture::~CamCapture()
{
}

// ------------------------------------------------------------------
// Public methods
// ------------------------------------------------------------------

void CamCapture::initCameras()
{
    // TODO: Initialize libcamera.
    //
    //   - Create CameraManager instance
    //   - Enumerate available cameras (expect 2 CSI)
    //   - Configure resolution, pixel format, exposure
    //   - Ensure /cf/images/ directory exists (mkdir -p)

    Fw::Logger::log("CamCapture: cameras initialized (primary=%d, secondary=%d)\n",
                    CAM_PRIMARY, CAM_SECONDARY);
}

// ------------------------------------------------------------------
// Command handlers
// ------------------------------------------------------------------

void CamCapture::CAPTURE_cmdHandler(
    FwOpcodeType opCode,
    U32 cmdSeq,
    U8 camId)
{
    if (camId > CAM_SECONDARY) {
        Fw::Logger::log("CamCapture: invalid camera ID %u\n", camId);
        this->log_WARNING_HI_CAPTURE_FAIL(camId, "invalid camera ID");
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }

    this->doCapture(camId);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void CamCapture::SET_CAMERA_cmdHandler(
    FwOpcodeType opCode,
    U32 cmdSeq,
    U8 camId)
{
    if (camId > CAM_SECONDARY) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }

    m_activeCam = camId;
    Fw::Logger::log("CamCapture: active camera set to %u\n", camId);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// ------------------------------------------------------------------
// Port handlers
// ------------------------------------------------------------------

void CamCapture::schedIn_handler(
    FwIndexType portNum,
    U32 context)
{
    this->doCapture(m_activeCam);
}

// ------------------------------------------------------------------
// Internal helpers
// ------------------------------------------------------------------

void CamCapture::doCapture(U8 camId)
{
    this->log_ACTIVITY_LO_CAPTURE_START(camId);

    // TODO: Capture image via libcamera.
    //
    //   1. Request frame from camera[camId]
    //   2. Save to /cf/images/img_<seqNum>.raw
    //   3. Record file size and timestamp
    //   4. Publish telemetry and event
    //
    // For now, just log the attempt and increment counters.

    m_seqNum++;
    m_captureCount++;

    // TODO: Set m_lastFileSize from actual file
    // TODO: Set m_lastCaptureTime from time port

    this->tlmWrite_captureCount(m_captureCount);
    this->tlmWrite_lastCaptureTime(m_lastCaptureTime);
    this->tlmWrite_lastFileSize(m_lastFileSize);

    Fw::Logger::log("CamCapture: capture requested cam=%u seq=%u (not yet implemented)\n",
                    camId, m_seqNum);
}

}  // namespace BacSbc
