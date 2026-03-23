// ======================================================================
// \title  CamCapture.cpp
// \author nate
// \brief  cpp file for CamCapture component implementation class
// ======================================================================

#include "BacSbc/Components/CamCapture/CamCapture.hpp"

#include <Fw/Logger/Logger.hpp>
#include <Os/FileSystem.hpp>
#include "CamCapture.hpp"

namespace BacSbc {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

CamCapture ::CamCapture(const char* const compName)
    : CamCaptureComponentBase(compName),
      m_captureCount(0),
      m_lastCaptureTime(0),
      m_lastFileSize(0),
      m_activeCam(Camera::Primary),
      m_seqNum(0),
      m_camerasReady(false) {}

CamCapture ::~CamCapture() {}

void CamCapture ::configure(const char* storageDir) {
    strncpy(m_storageDir, storageDir, FileNameStringSize - 1);

    if (Os::FileSystem::createDirectory(m_storageDir) != Os::FileSystem::OP_OK) {
        Fw::Logger::log("CamCapture: failed to create storage dir %s\n", storageDir);
        return;  // TODO: better error handling
    }

    // TODO: libcamera initialization
    // m_camerasReady = true;
}

void CamCapture ::doCapture(Camera camId) {
    this->log_ACTIVITY_LO_CAPTURE_START(camId);

    char filename[FileNameStringSize];
    Fw::Time now = this->getTime();
    const U32 epoch = static_cast<U32>(now.getSeconds());

    (void)snprintf(filename, FileNameStringSize, "%s/cam%u_%u_%05u.raw", m_storageDir, static_cast<U8>(camId), epoch,
                   m_seqNum);
    if (!m_camerasReady) {
        this->log_WARNING_HI_CAPTURE_FAIL(camId, Fw::String("cameras not initialized"));
        return;
    }

    // TODO: libcamera capture sequence

    m_seqNum++;
    m_captureCount++;

    now = this->getTime();
    m_lastCaptureTime = static_cast<U32>(now.getSeconds());

    this->tlmWrite_captureCount(m_captureCount);
    this->tlmWrite_lastCaptureTime(m_lastCaptureTime);
    this->tlmWrite_lastFileSize(m_lastFileSize);

    this->log_ACTIVITY_HI_CAPTURE_COMPLETE(camId, m_lastFileSize, Fw::String(filename));
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void CamCapture ::schedIn_handler(FwIndexType portNum, U32 context) {
    this->doCapture(m_activeCam);
}

void CamCapture ::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(0, key);
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void CamCapture ::CAPTURE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, Camera camId) {
    doCapture(camId);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void CamCapture ::SET_CAMERA_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, Camera camId) {
    m_activeCam = camId;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace BacSbc
