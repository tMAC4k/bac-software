# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T3: Heartbeat 2 Hz test in Renode
#
# Validates heartbeat exchange at 2 Hz (500 ms interval) between two nodes.
# The firmware runs continuously; in Renode we validate its first periodic
# health report on both nodes.
#
# Expected UART output:
#   "=== T3: Heartbeat 2 Hz (infinite, LED visual) ==="
#   "T3: TX=N gaps=0 lost_events=0 peer=ALIVE"

*** Settings ***
Library          String
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     300 seconds

*** Variables ***
${NODE_A_ELF}    ${CURDIR}/../../app/build_t3_a/zephyr/zephyr.elf
${NODE_B_ELF}    ${CURDIR}/../../app/build_t3_b/zephyr/zephyr.elf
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

    ${mcu1_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu1  timeout=120
    ${mcu2_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu2  timeout=120
    Set Suite Variable       ${MCU1}  ${mcu1_uart}
    Set Suite Variable       ${MCU2}  ${mcu2_uart}

*** Test Cases ***
T3 Heartbeat Exchange
    [Documentation]    Two nodes exchange heartbeats at 2 Hz
    Setup Simulation
    Start Emulation

    # Verify both nodes received gap-free heartbeats from an alive peer.
    Wait For Line On Uart    T3: TX=\\d+ gaps=0 lost_events=0 peer=ALIVE    treatAsRegex=true    testerId=${MCU1}
    Wait For Line On Uart    T3: TX=\\d+ gaps=0 lost_events=0 peer=ALIVE    treatAsRegex=true    testerId=${MCU2}
