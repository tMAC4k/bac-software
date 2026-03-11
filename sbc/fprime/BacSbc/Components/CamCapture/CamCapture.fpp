module BacSbc {
    enum Camera : U8 {
      Primary = 0,
      Secondary = 1
    }

    @ Camera capture component.
    @ Wraps the libcamera API for the dual CSI cameras on the CM5 carrier
    @ board. Captures are triggered by ground command or scheduled by a
    @ rate group. Images are stored to non-volatile storage and metadata
    @ is published for downlink.
    active component CamCapture {

        # ------------------------------------------------------------------
        # Commands
        # ------------------------------------------------------------------

        @ Trigger a single image capture.
        @ @param camId  Camera to capture from (0 = primary, 1 = secondary)
        async command CAPTURE( \
            camId: Camera @< Camera ID (0 = payload, 1 = star tracker)
        )

        @ Select the active camera for scheduled captures.
        @ @param camId  Camera to use for rate-group-triggered captures
        async command SET_CAMERA( \
            camId: Camera @< Camera ID (0 = payload, 1 = star tracker)
        )

        # ------------------------------------------------------------------
        # Telemetry
        # ------------------------------------------------------------------

        @ Total images captured since last reset.
        telemetry captureCount: U32

        @ Timestamp of the last successful capture (mission elapsed seconds).
        telemetry lastCaptureTime: U32

        @ File size of the last captured image in bytes.
        telemetry lastFileSize: U32

        # ------------------------------------------------------------------
        # Events
        # ------------------------------------------------------------------

        @ Image capture started.
        event CAPTURE_START( \
            camId: Camera @< Camera being captured
        ) \
            severity activity low \
            format "CamCapture: capture started on camera {}"

        @ Image capture completed successfully.
        event CAPTURE_COMPLETE( \
            camId: Camera           @< Camera that was captured
            fileSize: U32       @< Image file size in bytes
            filename: string size FileNameStringSize @< Path to the captured image
        ) \
            severity activity high \
            format "CamCapture: captured cam {} - {} bytes - {}"

        @ Image capture failed.
        event CAPTURE_FAIL( \
            camId: Camera              @< Camera that failed
            reason: string size 80 @< Failure reason
        ) \
            severity warning high \
            format "CamCapture: capture failed on camera {} - {}"

        # ------------------------------------------------------------------
        # Ports
        # ------------------------------------------------------------------

        @ Scheduler input
        sync input port schedIn: Svc.Sched

        @ Health ping input
        async input port pingIn: Svc.Ping

        @ Health ping output
        output port pingOut: Svc.Ping

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

        @ Enables telemetry channels handling
        import Fw.Channel
    }
}

