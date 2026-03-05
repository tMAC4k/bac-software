# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — BacSbc Deployment Topology
#
# Defines connections between all component instances.
# This file is the single source of truth for the system wiring.

module BacSbc {

    topology BacSbc {

        # ------------------------------------------------------------------
        # Import all component instances
        # ------------------------------------------------------------------

        import BacSbc.cmdDisp
        import BacSbc.cmdSeq
        import BacSbc.eventLogger
        import BacSbc.textLogger
        import BacSbc.tlmChan
        import BacSbc.fileDownlink
        import BacSbc.fileUplink
        import BacSbc.fileManager
        import BacSbc.health
        import BacSbc.rateGroupDriver
        import BacSbc.rateGroup1Hz
        import BacSbc.rateGroup01Hz
        import BacSbc.posixTime
        import BacSbc.linuxTimer
        import BacSbc.fprimeFramer
        import BacSbc.fprimeDeframer

        import BacSbc.cspBridge
        import BacSbc.hkCollector
        import BacSbc.camCapture

        # ------------------------------------------------------------------
        # Command dispatch connections
        # ------------------------------------------------------------------

        connections Commands {
            # BAC custom components
            cspBridge.cmdRegOut -> cmdDisp.compCmdReg
            cspBridge.cmdIn -> cmdDisp.compCmdSend
            cspBridge.cmdResponseOut -> cmdDisp.compCmdStatus

            hkCollector.cmdRegOut -> cmdDisp.compCmdReg
            hkCollector.cmdIn -> cmdDisp.compCmdSend
            hkCollector.cmdResponseOut -> cmdDisp.compCmdStatus

            camCapture.cmdRegOut -> cmdDisp.compCmdReg
            camCapture.cmdIn -> cmdDisp.compCmdSend
            camCapture.cmdResponseOut -> cmdDisp.compCmdStatus
        }

        # ------------------------------------------------------------------
        # Event connections
        # ------------------------------------------------------------------

        connections Events {
            cspBridge.eventOut -> eventLogger.LogRecv
            cspBridge.textEventOut -> textLogger.TextLogger

            hkCollector.eventOut -> eventLogger.LogRecv
            hkCollector.textEventOut -> textLogger.TextLogger

            camCapture.eventOut -> eventLogger.LogRecv
            camCapture.textEventOut -> textLogger.TextLogger
        }

        # ------------------------------------------------------------------
        # Telemetry connections
        # ------------------------------------------------------------------

        connections Telemetry {
            cspBridge.tlmOut -> tlmChan.TlmRecv
            hkCollector.tlmOut -> tlmChan.TlmRecv
            camCapture.tlmOut -> tlmChan.TlmRecv
        }

        # ------------------------------------------------------------------
        # Time connections
        # ------------------------------------------------------------------

        connections Time {
            cspBridge.timeGetOut -> posixTime.timeGetPort
            hkCollector.timeGetOut -> posixTime.timeGetPort
            camCapture.timeGetOut -> posixTime.timeGetPort
        }

        # ------------------------------------------------------------------
        # Rate group connections
        # ------------------------------------------------------------------

        connections RateGroups {
            # 1 Hz rate group drives HkCollector
            rateGroup1Hz.RateGroupMemberOut[0] -> hkCollector.schedIn

            # 0.1 Hz rate group drives CamCapture (periodic captures)
            rateGroup01Hz.RateGroupMemberOut[0] -> camCapture.schedIn
        }

    }

}
