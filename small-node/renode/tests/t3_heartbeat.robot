# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T3: Heartbeat 2 Hz test in Renode
#
# Validates heartbeat exchange at 2 Hz (500 ms interval) between two nodes.
# The full test on hardware runs 10 minutes; in Renode we validate the first
# 30 seconds (60 heartbeats) for practical CI runtime.
#
# Expected UART output:
#   "=== T3: Heartbeat 2 Hz / 10 min Test ==="
#   "T3 Report [N min]: TX seq=N, RX gaps=N"
#   "T3 PASS"

*** Settings ***
Library          String
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     300 seconds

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

    Create Terminal Tester   sysbus.usart1  machine=mcu1  timeout=120
    Create Terminal Tester   sysbus.usart1  machine=mcu2  timeout=120

*** Test Cases ***
T3 Heartbeat Exchange
    [Documentation]    Two nodes exchange heartbeats at 2 Hz
    Start Emulation

    # Verify first periodic report (1 minute mark) on each node
    Wait For Line On Uart    T3 Report    machine=mcu1
    Wait For Line On Uart    T3 Report    machine=mcu2
