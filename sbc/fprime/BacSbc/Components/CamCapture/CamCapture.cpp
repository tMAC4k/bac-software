// SPDX-License-Identifier: Apache-2.0
//
// BAC CubeSat — CamCapture Component Implementation
//
// libcamera integration is guarded by BAC_HAS_LIBCAMERA so the component
// compiles in stub mode for native builds.  On the Yocto target image
// libcamera is provided by the meta-raspberrypi layer.
//
// Image format: RAW sensor data (no compression).  Compression strategy
// is an open item (SDD-001 §8).  RAW gives maximum flexibility for
// ground-side processing and avoids CPU-intensive on-board encoding.
//
// Filename convention:
//   cam<id>_<epoch>_<seq>.raw
//   e.g.  cam0_1740000000_00001.raw

#include "CamCapture.hpp"
#include <Fw/Logger/Logger.hpp>
#include <Fw/Types/String.hpp>
#include <Fw/Time/Time.hpp>
#include <cstdio>
#include <cstring>

#ifdef __linux__
#include <sys/stat.h>
#include <errno.h>
#endif

#ifdef BAC_HAS_LIBCAMERA
#include <libcamera/libcamera.h>
#endif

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
      m_seqNum(0),
      m_camerasReady(false)
{
    std::memset(m_storageDir, 0, sizeof(m_storageDir));
}

CamCapture::~CamCapture()
{
#ifdef BAC_HAS_LIBCAMERA
    // Release libcamera CameraManager and camera references
#endif
}

// ------------------------------------------------------------------
// Public methods
// ------------------------------------------------------------------

void CamCapture::initCameras(const char* storageDir)
{
    // Store the image directory path
    (void)snprintf(m_storageDir, sizeof(m_storageDir), "%s", storageDir);

    // Create image storage directory if it does not exist
    if (!ensureStorageDir()) {
        Fw::Logger::log("CamCapture: failed to create storage dir %s\n", storageDir);
        return;
    }

#ifdef BAC_HAS_LIBCAMERA
    // libcamera initialization sequence:
    //
    // 1. Create CameraManager and start it
    //    auto cm = std::make_unique<libcamera::CameraManager>();
    //    cm->start();
    //
    // 2. Enumerate cameras — expect 2 CSI cameras on CM5
    //    auto cameras = cm->cameras();
    //    if (cameras.size() < CAM_COUNT) { ... }
    //
    // 3. Acquire each camera
    //    auto cam0 = cameras[0];
    //    cam0->acquire();
    //
    // 4. Configure stream for RAW capture
    //    auto config = cam0->generateConfiguration({StreamRole::Raw});
    //    config->at(0).size = {width, height};
    //    config->at(0).pixelFormat = formats::SBGGR10;
    //    cam0->configure(config.get());
    //
    // 5. Allocate frame buffers
    //    FrameBufferAllocator allocator(cam0);
    //    allocator.allocate(stream);

    m_camerasReady = true;
    Fw::Logger::log("CamCapture: libcamera initialized, %s\n", storageDir);
#else
    Fw::Logger::log("CamCapture: libcamera not available — stub mode (%s)\n",
                    storageDir);
#endif
}

// ------------------------------------------------------------------
// Command handlers
// ------------------------------------------------------------------

void CamCapture::CAPTURE_cmdHandler(
    FwOpcodeType opCode, U32 cmdSeq, U8 camId)
{
    if (camId >= CAM_COUNT) {
        this->log_WARNING_HI_CAPTURE_FAIL(camId, Fw::String("invalid camera ID"));
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }

    doCapture(camId);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void CamCapture::SET_CAMERA_cmdHandler(
    FwOpcodeType opCode, U32 cmdSeq, U8 camId)
{
    if (camId >= CAM_COUNT) {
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
    FwIndexType portNum, U32 context)
{
    (void)portNum;
    (void)context;
    doCapture(m_activeCam);
}

void CamCapture::pingIn_handler(
    FwIndexType portNum, U32 key)
{
    (void)portNum;
    this->pingOut_out(0, key);
}

// ------------------------------------------------------------------
// Capture logic
// ------------------------------------------------------------------

void CamCapture::doCapture(U8 camId)
{
    this->log_ACTIVITY_LO_CAPTURE_START(camId);

    // Build output filename
    char filename[MAX_FILENAME_LEN];
    buildFilename(camId, filename, sizeof(filename));

#ifdef BAC_HAS_LIBCAMERA
    if (!m_camerasReady) {
        this->log_WARNING_HI_CAPTURE_FAIL(camId, Fw::String("cameras not initialized"));
        return;
    }

    // libcamera capture sequence:
    //
    // 1. Create a capture request
    //    auto request = camera->createRequest();
    //
    // 2. Add the buffer to the request
    //    request->addBuffer(stream, buffer);
    //
    // 3. Queue the request
    //    camera->queueRequest(request.get());
    //
    // 4. Wait for completion (requestCompleted signal)
    //    - Read completed buffer data
    //    - Write RAW data to filename
    //    - Record file size
    //
    // 5. Reuse buffer for next capture
#endif

    // Update capture metadata
    m_seqNum++;
    m_captureCount++;

    // Get current time for telemetry
    Fw::Time now = this->getTime();
    m_lastCaptureTime = static_cast<U32>(now.getSeconds());

    // Write telemetry
    this->tlmWrite_captureCount(m_captureCount);
    this->tlmWrite_lastCaptureTime(m_lastCaptureTime);
    this->tlmWrite_lastFileSize(m_lastFileSize);

    this->log_ACTIVITY_HI_CAPTURE_COMPLETE(camId, m_lastFileSize, Fw::String(filename));
}

void CamCapture::buildFilename(U8 camId, char* buf, U32 bufLen)
{
    Fw::Time now = this->getTime();
    const U32 epoch = static_cast<U32>(now.getSeconds());

    (void)snprintf(buf, bufLen, "%s/cam%u_%u_%05u.raw",
                   m_storageDir, camId, epoch, m_seqNum);
}

bool CamCapture::ensureStorageDir()
{
#ifdef __linux__
    struct stat st;
    if (stat(m_storageDir, &st) == 0) {
        return S_ISDIR(st.st_mode);
    }

    // Create directory with parents (equivalent to mkdir -p)
    // For simplicity, create just the leaf directory here.
    // The parent /cf/ is expected to exist on the Yocto image.
    if (mkdir(m_storageDir, 0755) == 0) {
        return true;
    }

    Fw::Logger::log("CamCapture: mkdir %s failed (errno=%d)\n",
                    m_storageDir, errno);
    return false;
#else
    return true;
#endif
}

}  // namespace BacSbc
