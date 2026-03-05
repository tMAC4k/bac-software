# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — CamCapture FPP Model
#
# Captures images from dual CSI cameras via libcamera (Linux userspace).
# Images are stored to /cf/images/ and metadata is published as telemetry.
#
# Cameras:
#   CAM0 — primary payload camera
#   CAM1 — secondary / star tracker camera

module BacSbc {

    @ Camera capture component.
    @ Wraps the libcamera API for the dual CSI cameras on the CM5 carrier
    @ board.  Captures are triggered by ground command or scheduled by a
    @ rate group.  Images are stored to non-volatile storage and metadata
    @ is published for downlink.
    active component CamCapture {

        # ------------------------------------------------------------------
        # Commands
        # ------------------------------------------------------------------

        @ Trigger a single image capture.
        @ @param camId  Camera to capture from (0 = primary, 1 = secondary)
        async command CAPTURE( \
            camId: U8 @< Camera ID (0 = payload, 1 = star tracker) \
        ) \
            opcode 0x00

        @ Select the active camera for scheduled captures.
        @ @param camId  Camera to use for rate-group-triggered captures
        async command SET_CAMERA( \
            camId: U8 @< Camera ID (0 = payload, 1 = star tracker) \
        ) \
            opcode 0x01

        # ------------------------------------------------------------------
        # Telemetry
        # ------------------------------------------------------------------

        @ Total images captured since last reset.
        telemetry captureCount: U32 \
            id 0

        @ Timestamp of the last successful capture (mission elapsed seconds).
        telemetry lastCaptureTime: U32 \
            id 1

        @ File size of the last captured image in bytes.
        telemetry lastFileSize: U32 \
            id 2

        # ------------------------------------------------------------------
        # Events
        # ------------------------------------------------------------------

        @ Image capture started.
        event CAPTURE_START( \
            camId: U8 @< Camera being captured \
        ) \
            severity activity low \
            format "CamCapture: capture started on camera {}"

        @ Image capture completed successfully.
        event CAPTURE_COMPLETE( \
            camId: U8           @< Camera that was captured \
            fileSize: U32       @< Image file size in bytes \
            filename: string size 64 @< Path to the captured image \
        ) \
            severity activity high \
            format "CamCapture: captured cam {} — {} bytes — {}"

        @ Image capture failed.
        event CAPTURE_FAIL( \
            camId: U8              @< Camera that failed \
            reason: string size 80 @< Failure reason \
        ) \
            severity warning high \
            format "CamCapture: capture failed on camera {} — {}"

        # ------------------------------------------------------------------
        # Ports
        # ------------------------------------------------------------------

        @ Scheduler input — driven by a 0.1 Hz rate group for periodic captures.
        sync input port schedIn: Svc.Sched

        @ Command receive port
        command recv port cmdIn

        @ Command registration port
        command reg port cmdRegOut

        @ Command response port
        command resp port cmdResponseOut

        @ Event output port
        event port eventOut

        @ Text event output port
        text event port textEventOut

        @ Telemetry output port
        telemetry port tlmOut

        @ Time get port
        time get port timeGetOut

    }

}
