# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — BacSbc Deployment Topology
#
# Uses v4 subtopology imports and pattern specifiers.
# Follows the Ref deployment pattern from the F Prime framework.

module BacSbc {

  topology BacSbc {

    # ------------------------------------------------------------------
    # Subtopology imports
    # ------------------------------------------------------------------

    import CdhCore.Subtopology
    import ComFprime.Subtopology
    import FileHandling.Subtopology

    # ------------------------------------------------------------------
    # Deployment-level instances
    # ------------------------------------------------------------------

    instance rateGroup1Comp
    instance rateGroup2Comp
    instance rateGroupDriverComp
    instance posixTime
    instance linuxTimer
    instance comDriver
    instance cmdSeq

    # BAC custom components
    instance cspBridge
    instance hkCollector
    instance camCapture

    # ------------------------------------------------------------------
    # Pattern graph specifiers (auto-wire standard interfaces)
    # ------------------------------------------------------------------

    command connections instance CdhCore.cmdDisp

    event connections instance CdhCore.events

    telemetry connections instance CdhCore.tlmSend

    text event connections instance CdhCore.textLogger

    health connections instance CdhCore.$health

    param connections instance FileHandling.prmDb

    time connections instance posixTime

    # ------------------------------------------------------------------
    # Rate group connections
    # ------------------------------------------------------------------

    connections RateGroups {

      # Linux timer drives the cycle
      linuxTimer.CycleOut -> rateGroupDriverComp.CycleIn

      # Rate group 1 (1 Hz) — HK, CSP bridge, health, file downlink, telemetry
      rateGroupDriverComp.CycleOut[Ports_RateGroups.rateGroup1] -> rateGroup1Comp.CycleIn
      rateGroup1Comp.RateGroupMemberOut[0] -> hkCollector.schedIn
      rateGroup1Comp.RateGroupMemberOut[1] -> cspBridge.schedIn
      rateGroup1Comp.RateGroupMemberOut[2] -> CdhCore.$health.Run
      rateGroup1Comp.RateGroupMemberOut[3] -> FileHandling.fileDownlink.Run
      rateGroup1Comp.RateGroupMemberOut[4] -> CdhCore.tlmSend.Run
      rateGroup1Comp.RateGroupMemberOut[5] -> ComFprime.comQueue.run
      rateGroup1Comp.RateGroupMemberOut[6] -> CdhCore.cmdDisp.run

      # Rate group 2 (0.1 Hz) — periodic camera captures
      rateGroupDriverComp.CycleOut[Ports_RateGroups.rateGroup2] -> rateGroup2Comp.CycleIn
      rateGroup2Comp.RateGroupMemberOut[0] -> camCapture.schedIn
      rateGroup2Comp.RateGroupMemberOut[1] -> cmdSeq.schedIn
    }

    # ------------------------------------------------------------------
    # Communication driver connections (comDriver <-> ComFprime)
    # ------------------------------------------------------------------

    connections Communications {
      comDriver.allocate      -> ComFprime.commsBufferManager.bufferGetCallee
      comDriver.deallocate    -> ComFprime.commsBufferManager.bufferSendIn

      # ComDriver <-> ComStub (Uplink)
      comDriver.$recv                     -> ComFprime.comStub.drvReceiveIn
      ComFprime.comStub.drvReceiveReturnOut -> comDriver.recvReturnIn

      # ComStub <-> ComDriver (Downlink)
      ComFprime.comStub.drvSendOut      -> comDriver.$send
      comDriver.ready         -> ComFprime.comStub.drvConnected
    }

    # ------------------------------------------------------------------
    # Cross-subtopology connections (CdhCore <-> ComFprime)
    # ------------------------------------------------------------------

    connections ComFprime_CdhCore {
      # Events and telemetry to ComQueue
      CdhCore.events.PktSend    -> ComFprime.comQueue.comPacketQueueIn[ComFprime.Ports_ComPacketQueue.EVENTS]
      CdhCore.tlmSend.PktSend   -> ComFprime.comQueue.comPacketQueueIn[ComFprime.Ports_ComPacketQueue.TELEMETRY]

      # Router <-> CmdDispatcher
      ComFprime.fprimeRouter.commandOut  -> CdhCore.cmdDisp.seqCmdBuff
      CdhCore.cmdDisp.seqCmdStatus       -> ComFprime.fprimeRouter.cmdResponseIn

      # CmdSequencer <-> CmdDispatcher
      cmdSeq.comCmdOut -> CdhCore.cmdDisp.seqCmdBuff
      CdhCore.cmdDisp.seqCmdStatus -> cmdSeq.cmdResponseIn
    }

    # ------------------------------------------------------------------
    # Cross-subtopology connections (ComFprime <-> FileHandling)
    # ------------------------------------------------------------------

    connections ComFprime_FileHandling {
      # File Downlink <-> ComQueue
      FileHandling.fileDownlink.bufferSendOut -> ComFprime.comQueue.bufferQueueIn[ComFprime.Ports_ComBufferQueue.FILE]
      ComFprime.comQueue.bufferReturnOut[ComFprime.Ports_ComBufferQueue.FILE] -> FileHandling.fileDownlink.bufferReturn

      # Router <-> FileUplink
      ComFprime.fprimeRouter.fileOut     -> FileHandling.fileUplink.bufferSendIn
      FileHandling.fileUplink.bufferSendOut -> ComFprime.fprimeRouter.fileBufferReturnIn
    }

  }

}
