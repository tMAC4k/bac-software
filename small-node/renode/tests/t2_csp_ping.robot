# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T2: CSP Ping test in Renode
#
# Validates CSP connectivity between two nodes over CAN.
# Node B (client) continuously sends CSP pings to Node A (server).
#
# Expected UART output:
#   "=== T2: CSP Ping-Pong (LED visual) ==="
#   "Ping 10: RTT=N ms (ok=10 fail=0)"

*** Settings ***
Library          String
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     120 seconds

*** Variables ***
${NODE_A_ELF}    ${CURDIR}/../../app/build_t2_a/zephyr/zephyr.elf
${NODE_B_ELF}    ${CURDIR}/../../app/build_t2_b/zephyr/zephyr.elf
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

    ${mcu1_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu1  timeout=60
    ${mcu2_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu2  timeout=60
    Set Suite Variable       ${MCU1}  ${mcu1_uart}
    Set Suite Variable       ${MCU2}  ${mcu2_uart}

*** Test Cases ***
T2 CSP Ping
    [Documentation]    Node B completes 10 CSP pings to Node A without failures
    Setup Simulation
    Start Emulation

    # Client (mcu2) should report its first ten pings without failures.
    Wait For Line On Uart    (ok=10 fail=0)    testerId=${MCU2}
