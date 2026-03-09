# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T1: Raw CAN TX/RX test in Renode
#
# Validates that two STM32F405 nodes can exchange raw CAN frames.
# Node A sends 100 frames at CAN ID 0x100, Node B receives them.
#
# Expected UART output from firmware:
#   "=== T1: Raw CAN TX/RX Test ==="
#   "T1 Server: waiting for 100 frames on CAN ID 0x100"
#   "T1 PASS: received N/100 frames"       (server)
#   "T1 Client: PASS — all frames sent"    (client)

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
T1 Raw CAN TX/RX
    [Documentation]    Two nodes exchange 100 raw CAN frames
    Start Emulation

    # Server: "T1 PASS: received 100/100 frames"
    Wait For Line On Uart    T1 PASS    machine=mcu1
    # Client: "T1 Client: PASS"
    Wait For Line On Uart    T1 Client: PASS    machine=mcu2
