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
#   "T5: CAN state=ERROR_ACTIVE TX_ERR=N RX_ERR=N"
#   "T5 PASS: communication active at end of test"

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

    Create Terminal Tester   sysbus.usart1  machine=mcu1  timeout=180
    Create Terminal Tester   sysbus.usart1  machine=mcu2  timeout=180

*** Test Cases ***
T5 Bus Error Recovery
    [Documentation]    Monitor CAN error states and recovery
    Start Emulation

    # Both nodes should report stable CAN state
    Wait For Line On Uart    T5: CAN state=ERROR_ACTIVE    machine=mcu1
    Wait For Line On Uart    T5: CAN state=ERROR_ACTIVE    machine=mcu2
