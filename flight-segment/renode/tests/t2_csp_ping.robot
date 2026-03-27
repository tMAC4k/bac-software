# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T2: CSP Ping test in Renode
#
# Validates CSP connectivity between two nodes over CAN.
# Node B (client) sends 10 CSP pings to Node A (server).
#
# Expected UART output:
#   "=== T2: CSP Ping Test ==="
#   "Ping N/10: RTT = N ms"
#   "T2 PASS"

*** Settings ***
Library          String
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     120 seconds

*** Variables ***
${NODE_A_ELF}    ${CURDIR}/../../app/build_node_a/zephyr/zephyr.elf
${NODE_B_ELF}    ${CURDIR}/../../app/build_node_b/zephyr/zephyr.elf
${PLATFORM}      ${CURDIR}/../platforms/micromod_stm32f405.repl

*** Keywords ***
Setup
    Execute Command          emulation CreateCANHub "canHub"

    Execute Command          mach create "mcu1"
    Execute Command          machine LoadPlatformDescription @${PLATFORM}
    Execute Command          sysbus LoadELF @${NODE_A_ELF}
    Execute Command          connector Connect sysbus.can1 canHub

    Execute Command          mach create "mcu2"
    Execute Command          machine LoadPlatformDescription @${PLATFORM}
    Execute Command          sysbus LoadELF @${NODE_B_ELF}
    Execute Command          connector Connect sysbus.can1 canHub

    Execute Command          emulation SetGlobalQuantum "0.000025"

    Create Terminal Tester   sysbus.usart1  machine=mcu1  timeout=60
    Create Terminal Tester   sysbus.usart1  machine=mcu2  timeout=60

*** Test Cases ***
T2 CSP Ping
    [Documentation]    Node B pings Node A 10 times via CSP over CAN
    Start Emulation

    # Client (mcu2) should report all pings successful
    Wait For Line On Uart    T2 PASS    machine=mcu2
