# SPDX-License-Identifier: Apache-2.0
#
# Verifies that both bxCAN controllers used by the EPS leave reset sleep/init
# state when Zephyr opens the primary and redundant CSP interfaces.

*** Settings ***
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     60 seconds

*** Variables ***
${EPS_ELF}       ${CURDIR}/../../app/build_eps_node/zephyr/zephyr.elf
${PLATFORM}      ${CURDIR}/../platforms/eps_stm32f405.repl
${FIXED_CAN}     ${CURDIR}/../platforms/bac_stmcan.repl
${FIXED_CAN_CS}  ${CURDIR}/../peripherals/BacStmCan.cs

*** Test Cases ***
EPS Primary And Redundant CAN Initialize
    Execute Command          include @${FIXED_CAN_CS}
    Execute Command          mach create "eps"
    Execute Command          machine LoadPlatformDescription @${PLATFORM}
    Execute Command          sysbus Unregister sysbus.can2
    Execute Command          sysbus Unregister sysbus.can1
    Execute Command          machine LoadPlatformDescription @${FIXED_CAN}
    Execute Command          sysbus LoadELF @${EPS_ELF}
    Execute Command          cpu PerformanceInMips 72

    ${eps_uart}=             Create Terminal Tester  sysbus.uart4  machine=eps  timeout=30
    Start Emulation
    Wait For Line On Uart    Redundant CAN interface ready (standby)  testerId=${eps_uart}
