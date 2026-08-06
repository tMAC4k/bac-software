# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — T6: native F' SBC commands three Renode MCU nodes.
#
# This is a host-integration test: vcan0, fprime-gds, and the native BacSbc
# process must already be running. The test owns the Renode side, sends a NOP
# through F' to each node, and verifies that each firmware command server
# receives and successfully executes it.

*** Settings ***
Library          Process
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     120 seconds

*** Variables ***
${MCU1_ELF}      ${CURDIR}/../../app/build_mcu1_renode/zephyr/zephyr.elf
${MCU2_ELF}      ${CURDIR}/../../app/build_mcu2_renode/zephyr/zephyr.elf
${EPS_ELF}       ${CURDIR}/../../app/build_eps_renode/zephyr/zephyr.elf
${MCU_PLATFORM}  ${CURDIR}/../platforms/micromod_stm32f405.repl
${EPS_PLATFORM}  ${CURDIR}/../platforms/eps_stm32f405.repl
${FIXED_CAN}     ${CURDIR}/../platforms/bac_stmcan.repl
${FIXED_CAN_CS}  ${CURDIR}/../peripherals/BacStmCan.cs
${VCAN}          vcan0
${CLI}           ${CURDIR}/../../../large-node/fprime/fprime-venv/bin/fprime-cli
${DICTIONARY}    ${CURDIR}/../../../large-node/fprime/build-artifacts/Linux/BacSbc/dict/BacSbcTopologyDictionary.json

*** Keywords ***
Require Host F Prime Stack
    ${link_result}=    Run Process    ip    link    show    ${VCAN}
    Should Be Equal As Integers    ${link_result.rc}    0
    ${sbc_result}=    Run Process    pgrep    -f    BacSbc.*-c ${VCAN}
    Should Be Equal As Integers    ${sbc_result.rc}    0

Setup Four Node Simulation
    Execute Command          include @${FIXED_CAN_CS}
    Execute Command          emulation CreateCANHub "canHub"

    Execute Command          mach create "mcu1"
    Execute Command          machine LoadPlatformDescription @${MCU_PLATFORM}
    Execute Command          sysbus Unregister sysbus.can2
    Execute Command          sysbus Unregister sysbus.can1
    Execute Command          machine LoadPlatformDescription @${FIXED_CAN}
    Execute Command          sysbus LoadELF @${MCU1_ELF}
    Execute Command          connector Connect sysbus.can1 canHub
    Execute Command          cpu PerformanceInMips 168

    Execute Command          mach create "mcu2"
    Execute Command          machine LoadPlatformDescription @${MCU_PLATFORM}
    Execute Command          sysbus Unregister sysbus.can2
    Execute Command          sysbus Unregister sysbus.can1
    Execute Command          machine LoadPlatformDescription @${FIXED_CAN}
    Execute Command          sysbus LoadELF @${MCU2_ELF}
    Execute Command          connector Connect sysbus.can1 canHub
    Execute Command          cpu PerformanceInMips 168

    Execute Command          mach create "eps"
    Execute Command          machine LoadPlatformDescription @${EPS_PLATFORM}
    Execute Command          sysbus Unregister sysbus.can2
    Execute Command          sysbus Unregister sysbus.can1
    Execute Command          machine LoadPlatformDescription @${FIXED_CAN}
    Execute Command          sysbus LoadELF @${EPS_ELF}
    Execute Command          connector Connect sysbus.can1 canHub
    Execute Command          cpu PerformanceInMips 72

    Execute Command          mach set "mcu1"
    Execute Command          machine CreateSocketCANBridge "socketcan" "${VCAN}"
    Execute Command          connector Connect socketcan canHub
    Execute Command          emulation SetGlobalQuantum "0.000025"

    ${mcu1_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu1  timeout=60
    ${mcu2_uart}=             Create Terminal Tester  sysbus.usart1  machine=mcu2  timeout=60
    ${eps_uart}=              Create Terminal Tester  sysbus.uart4   machine=eps   timeout=60
    Set Suite Variable       ${MCU1}  ${mcu1_uart}
    Set Suite Variable       ${MCU2}  ${mcu2_uart}
    Set Suite Variable       ${EPS}   ${eps_uart}

Send F Prime NOP
    [Arguments]    ${node}
    ${event_process}=    Start Process
    ...    ${CLI}
    ...    events
    ...    --dictionary
    ...    ${DICTIONARY}
    ...    --timeout
    ...    10
    ...    --search
    ...    MCU_CMD_ACK
    Sleep    1 second
    ${result}=    Run Process
    ...    ${CLI}
    ...    command-send
    ...    --dictionary
    ...    ${DICTIONARY}
    ...    BacSbc.cspBridge.SEND_MCU_CMD
    ...    --arguments
    ...    ${node}
    ...    NOP
    ...    0
    ...    0
    Should Be Equal As Integers    ${result.rc}    0
    ${event_result}=    Wait For Process    ${event_process}    timeout=15 seconds    on_timeout=terminate
    Should Be Equal As Integers    ${event_result.rc}    0
    Should Contain    ${event_result.stdout}    MCU node ${node}: cmd NOP
    Should Contain    ${event_result.stdout}    acked with status 0
    # fprime-cli creates a short-lived ZeroMQ producer for each invocation.
    # Give its disconnect time to settle before replacing it with the next
    # producer; otherwise a successful CLI process can still lose the packet.
    Sleep    1 second

*** Test Cases ***
T6 F Prime Commands All MCU Nodes
    [Documentation]    F' node 1 sends NOP and receives the generated ack from nodes 2, 3, and 4
    Require Host F Prime Stack
    Setup Four Node Simulation
    Start Emulation

    Wait For Line On Uart    MCU-1 common services ready    testerId=${MCU1}
    Wait For Line On Uart    MCU-2 common services ready    testerId=${MCU2}
    Wait For Line On Uart    EPS node init complete         testerId=${EPS}

    Send F Prime NOP    MCU1
    Wait For Line On Uart    cmd 0 seq    testerId=${MCU1}
    Send F Prime NOP    MCU2
    Wait For Line On Uart    cmd 0 seq    testerId=${MCU2}
    Send F Prime NOP    EPS
    Wait For Line On Uart    cmd 0 seq    testerId=${EPS}

    # Regression: the original 768-byte deferred-logger stack faulted during
    # interrupt entry after roughly 31.5 seconds of CSP trace traffic.
    Sleep    35 seconds
    Send F Prime NOP    MCU1
