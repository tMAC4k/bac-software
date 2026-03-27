# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T4: Fragmented HK (64-byte) test in Renode
#
# Validates CSP fragmentation over CAN for 64-byte housekeeping packets.
# Node B (client) sends 5 HK requests to Node A (server).
# Each 64-byte response is fragmented across ~16 CAN frames by CSP CFP.
#
# Expected UART output:
#   "=== T4: Fragmented HK (64-byte) Test ==="
#   "HK N/5: size=64, temp=..."
#   "T4 PASS"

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
T4 Fragmented HK
    [Documentation]    5 fragmented 64-byte HK request/response exchanges
    Start Emulation

    # Client (mcu2) should report all 5 responses received
    Wait For Line On Uart    T4 PASS    machine=mcu2
