# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T4: Fragmented HK (64-byte) test in Renode
#
# Validates CSP fragmentation over CAN for 64-byte housekeeping packets.
# Node B (client) continuously sends HK requests to Node A (server).
# Each 64-byte response is fragmented across 9 CAN frames by CSP CFP.
#
# Expected UART output:
#   "=== T4: Fragmented HK 64-byte (infinite, LED visual) ==="
#   "T4: round=5 ok=5 fail=0 ..."

*** Settings ***
Library          String
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     120 seconds

*** Variables ***
${NODE_A_ELF}    ${CURDIR}/../../app/build_t4_a/zephyr/zephyr.elf
${NODE_B_ELF}    ${CURDIR}/../../app/build_t4_b/zephyr/zephyr.elf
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

    # Renode completes CAN transmission without modeling wire time. Use a
    # tighter quantum for the nine-frame CSP burst so the receiving CPU can
    # drain the bxCAN FIFO between frames, as it would on a 500 kbit/s bus.
    Execute Command          emulation SetGlobalQuantum "0.000005"

    ${mcu1_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu1  timeout=60
    ${mcu2_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu2  timeout=60
    Set Suite Variable       ${MCU1}  ${mcu1_uart}
    Set Suite Variable       ${MCU2}  ${mcu2_uart}

*** Test Cases ***
T4 Fragmented HK
    [Documentation]    5 fragmented 64-byte HK request/response exchanges
    Setup Simulation
    Start Emulation

    # Client (mcu2) should report its first five responses without failures.
    Wait For Line On Uart    T4: round=5 ok=5 fail=0    testerId=${MCU2}
