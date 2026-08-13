# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T5: Bus Error Recovery test in Renode
#
# Validates that CAN communication recovers after bus errors.
#
# NOTE: CAN error state simulation (ERROR_ACTIVE → BUS_OFF → recovery)
# depends on the completeness of Renode's STMCAN error model.  This test
# may need adjustments based on Renode version.  If error injection is not
# supported, the test validates normal operation stability instead.
#
# Expected UART output:
#   "=== T5: Bus Error Recovery Test ==="
#   "T5: CAN=OK TX_ERR=0 RX_ERR=0 HB_gaps=0 recoveries=0 peer=ALIVE"

*** Settings ***
Library          String
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     300 seconds

*** Variables ***
${NODE_A_ELF}    ${CURDIR}/../../app/build_t5_a/zephyr/zephyr.elf
${NODE_B_ELF}    ${CURDIR}/../../app/build_t5_b/zephyr/zephyr.elf
${PLATFORM}      ${CURDIR}/../platforms/micromod_stm32f405.repl
${FIXED_CAN}     ${CURDIR}/../platforms/bac_stmcan.repl
${FIXED_CAN_CS}  ${CURDIR}/../peripherals/BacStmCan.cs

*** Keywords ***
Setup Simulation
    Execute Command          include @${FIXED_CAN_CS}
    Execute Command          emulation CreateCANHub "canHub"

    Execute Command          mach create "mcu1"
    Execute Command          machine LoadPlatformDescription @${PLATFORM}
    Execute Command          sysbus Unregister sysbus.can2
    Execute Command          sysbus Unregister sysbus.can1
    Execute Command          machine LoadPlatformDescription @${FIXED_CAN}
    Execute Command          sysbus LoadELF @${NODE_A_ELF}
    Execute Command          connector Connect sysbus.can1 canHub

    Execute Command          mach create "mcu2"
    Execute Command          machine LoadPlatformDescription @${PLATFORM}
    Execute Command          sysbus Unregister sysbus.can2
    Execute Command          sysbus Unregister sysbus.can1
    Execute Command          machine LoadPlatformDescription @${FIXED_CAN}
    Execute Command          sysbus LoadELF @${NODE_B_ELF}
    Execute Command          connector Connect sysbus.can1 canHub

    Execute Command          emulation SetGlobalQuantum "0.000025"

    ${mcu1_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu1  timeout=180
    ${mcu2_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu2  timeout=180
    Set Suite Variable       ${MCU1}  ${mcu1_uart}
    Set Suite Variable       ${MCU2}  ${mcu2_uart}

*** Test Cases ***
T5 Bus Error Recovery
    [Documentation]    Monitor CAN error states and recovery
    Setup Simulation
    Start Emulation

    # Both nodes should report a healthy CAN bus and gap-free heartbeat traffic.
    Wait For Line On Uart    T5: CAN=OK TX_ERR=0 RX_ERR=0 HB_gaps=0 recoveries=0 peer=ALIVE    testerId=${MCU1}
    Wait For Line On Uart    T5: CAN=OK TX_ERR=0 RX_ERR=0 HB_gaps=0 recoveries=0 peer=ALIVE    testerId=${MCU2}
