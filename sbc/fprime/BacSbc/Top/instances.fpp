# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — BacSbc Deployment Instance Definitions
#
# Declares all component instances and assigns base IDs for commands,
# telemetry, events, and parameters.

module BacSbc {

    # ------------------------------------------------------------------
    # F Prime framework component instances
    # ------------------------------------------------------------------

    instance cmdDisp: Svc.CommandDispatcher base id 0x0100

    instance cmdSeq: Svc.CmdSequencer base id 0x0200

    instance eventLogger: Svc.ActiveLogger base id 0x0300

    instance textLogger: Svc.PassiveTextLogger base id 0x0400

    instance tlmChan: Svc.TlmChan base id 0x0500

    instance fileDownlink: Svc.FileDownlink base id 0x0600

    instance fileUplink: Svc.FileUplink base id 0x0700

    instance fileManager: Svc.FileManager base id 0x0800

    instance health: Svc.Health base id 0x0900

    instance rateGroupDriver: Svc.RateGroupDriver base id 0x0A00

    instance rateGroup1Hz: Svc.ActiveRateGroup base id 0x0B00

    instance rateGroup01Hz: Svc.ActiveRateGroup base id 0x0C00

    instance posixTime: Svc.PosixTime base id 0x0D00

    instance linuxTimer: Svc.LinuxTimer base id 0x0E00

    instance fprimeFramer: Svc.Framer base id 0x0F00

    instance fprimeDeframer: Svc.Deframer base id 0x1000

    # ------------------------------------------------------------------
    # BAC custom component instances
    # ------------------------------------------------------------------

    instance cspBridge: BacSbc.CspBridge base id 0x1100

    instance hkCollector: BacSbc.HkCollector base id 0x1200

    instance camCapture: BacSbc.CamCapture base id 0x1300

}
