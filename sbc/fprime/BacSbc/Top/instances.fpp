# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — BacSbc Deployment Instance Definitions
#
# Declares deployment-level component instances.
# Framework instances provided by subtopologies (CdhCore, ComFprime,
# FileHandling) are NOT declared here — they come from the imports.

module BacSbc {

  # ----------------------------------------------------------------------
  # Defaults
  # ----------------------------------------------------------------------

  module Default {
    constant QUEUE_SIZE = 10
    constant STACK_SIZE = 64 * 1024
  }

  # ----------------------------------------------------------------------
  # Rate group enum
  # ----------------------------------------------------------------------

  enum Ports_RateGroups {
    rateGroup1
    rateGroup2
  }

  # ----------------------------------------------------------------------
  # Active component instances
  # ----------------------------------------------------------------------

  instance rateGroup1Comp: Svc.ActiveRateGroup base id 0x10001000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 43

  instance rateGroup2Comp: Svc.ActiveRateGroup base id 0x10002000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 42

  instance cmdSeq: Svc.CmdSequencer base id 0x10006000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 20

  # BAC custom components

  instance cspBridge: BacSbc.CspBridge base id 0x10100000 \
    queue size 20 \
    stack size 65536 \
    priority 40

  instance hkCollector: BacSbc.HkCollector base id 0x10101000 \
    queue size Default.QUEUE_SIZE \
    stack size 32768 \
    priority 50

  instance camCapture: BacSbc.CamCapture base id 0x10102000 \
    queue size Default.QUEUE_SIZE \
    stack size 65536 \
    priority 90

  # ----------------------------------------------------------------------
  # Passive component instances
  # ----------------------------------------------------------------------

  instance posixTime: Svc.PosixTime base id 0x10020000

  instance rateGroupDriverComp: Svc.RateGroupDriver base id 0x10021000

  instance linuxTimer: Svc.LinuxTimer base id 0x10024000

  instance comDriver: Drv.TcpClient base id 0x10025000

}
