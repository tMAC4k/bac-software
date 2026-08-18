# BAC medium-node F Prime/Zephyr Renode simulation

This directory contains an isolated proof of concept for running an F Prime
deployment on Zephyr in Renode. It does not share a West workspace or build
directory with `small-node/` or `large-node/`.

## Baseline

- MCU: STM32H743ZI (Cortex-M7, 2 MiB flash, 1 MiB aggregate SRAM)
- Zephyr board: `nucleo_h743zi`
- Renode platform: `nucleo_h753zi.repl` (the H753 is peripheral-compatible
  with the H743 used by the firmware)
- F Prime Zephyr reference commit: `ab78c44`
- F Prime: v4.1.1
- Zephyr: v4.3.0

The reference is cloned into the ignored `.workspace/` directory. The BAC
repository stores only the pin, a small patch, build/run tooling, and tests.

The older reference commit is intentional. The current upstream `devel` head
is undergoing an F Prime API migration and did not provide a reproducible
build when this simulation was created.

## First-time setup

From the BAC repository root:

```sh
medium-node/tools/setup.sh
medium-node/tools/build.sh
```

Setup downloads the pinned reference and its submodules, creates an isolated
Python environment, installs the F Prime and Renode test dependencies, and
populates its Zephyr workspace.

## Run with the Renode GUI

```sh
medium-node/tools/run.sh
```

When run from a VS Code Remote SSH terminal without a graphical display, the
script starts the repository's virtual X11/noVNC desktop automatically. Open
the forwarded port 6080 URL printed by the script to view Renode. On a local
desktop or an X11-forwarded SSH session, Renode uses the existing display.

At the Renode monitor, enter `start`. The USART3 analyzer should show:

```text
*** Booting Zephyr OS build ... ***
BAC medium-node F Prime/Zephyr simulation starting
BAC medium-node F Prime topology ready
```

The same USART carries the F Prime GDS byte stream after initialization, so
binary characters following the readable startup lines are expected.

## Run Renode with the F Prime Web GDS

The managed launcher starts Renode, exposes USART3 as
`/tmp/bac-medium-uart`, and connects F Prime GDS to it using the generated
topology dictionary:

```sh
medium-node/tools/gds.sh start
```

Open the URLs printed by the command (VS Code Remote SSH forwards both ports):

- F Prime GDS: `http://127.0.0.1:5000`
- Renode GUI: `http://127.0.0.1:6080/vnc.html?autoconnect=1&resize=scale`

The GDS decodes the binary CCSDS frames visible in the raw UART analyzer into
events and channels. Live downlink decoding has been verified. The browser and
GDS accept commands, but an end-to-end command acknowledgement through the
current Renode STM32H7 UART RX path has not yet been verified; do not treat a
WebUI "success" response alone as proof that the firmware dispatched it.

Manage the background services with:

```sh
medium-node/tools/gds.sh status
medium-node/tools/gds.sh logs
medium-node/tools/gds.sh stop
```

## Automated smoke test

```sh
medium-node/tools/test.sh
```

The test boots the image and verifies all three startup milestones, including
successful initialization of the F Prime topology.

## Current scope

This is deliberately an isolated topology simulation. It proves that a real
F Prime deployment can run on a Renode-supported STM32 with Zephyr and
exchange CCSDS traffic with the desktop GDS over an emulated UART. It does not
yet provide CSP, CAN, or BAC commands.

The next increment should add a Zephyr-native CSP/CAN transport component and
reuse the platform-independent BAC protocol behavior from the large-node
`CspBridge`.

## Renode power-register shim

Zephyr enables STM32 backup-domain access during H743 startup and waits for
the PWR DBP bit to read back. Renode 1.16.1 tags that register range but does
not model the storage behavior. `renode/platforms/stm32h7_pwr.repl` supplies a
small mapped register bank so the real Zephyr initialization can proceed. It
does not bypass any F Prime or application behavior.
