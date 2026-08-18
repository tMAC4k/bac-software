*** Settings ***
Suite Setup      Setup
Suite Teardown   Teardown
Test Timeout     60 seconds

*** Variables ***
${ELF}    ${CURDIR}/../../.workspace/fprime-zephyr-reference/build-fprime-automatic-zephyr/zephyr/zephyr.elf
${PWR}    ${CURDIR}/../platforms/stm32h7_pwr.repl

*** Keywords ***
Setup Simulation
    Execute Command    mach create "medium"
    Execute Command    include @platforms/boards/nucleo_h753zi.repl
    Execute Command    machine LoadPlatformDescription @${PWR}
    Execute Command    sysbus LoadELF @${ELF}
    ${uart}=    Create Terminal Tester    sysbus.usart3    machine=medium    timeout=30
    Set Suite Variable    ${UART}    ${uart}

*** Test Cases ***
F Prime Topology Boots On Zephyr
    Setup Simulation
    Start Emulation
    Wait For Line On Uart    Booting Zephyr OS    testerId=${UART}
    Wait For Line On Uart    BAC medium-node F Prime/Zephyr simulation starting    testerId=${UART}
    Wait For Line On Uart    BAC medium-node F Prime topology ready    testerId=${UART}
