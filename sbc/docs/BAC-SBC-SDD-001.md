# BAC-SBC-SDD-001 — SBC Software Design Description

**Document ID:** BAC-SBC-SDD-001
**Version:** 0.7.0 (Draft)
**Date:** 2026-06-09
**Status:** Draft — aarch64 Yocto image, networking, GDS and RAUC A/B OTA validated on CM5 hardware
**License:** CC BY-SA 4.0

---

## Table of Contents

1. [Purpose](#1-purpose)
2. [Hardware Context](#2-hardware-context)
3. [Software Stack](#3-software-stack)
4. [F Prime Component Descriptions](#4-f-prime-component-descriptions)
5. [Component Base ID Allocation](#5-component-base-id-allocation)
6. [Topology Connections](#6-topology-connections)
7. [Data Flow](#7-data-flow)
8. [Shared Headers](#8-shared-headers)
9. [Ground Interface](#9-ground-interface)
10. [Platform, Boot and OTA (meta-bac)](#10-platform-boot-and-ota-meta-bac)
11. [Open Items](#11-open-items)
- [Appendix A — Revision History](#appendix-a--revision-history)

---

## 1. Purpose

This document describes the software architecture of the Single Board Computer
(SBC) subsystem of the BAC CubeSat. The SBC runs NASA F Prime (v4.x) on a minimal
Yocto Linux image on the Raspberry Pi CM5 carrier board.

## 2. Hardware Context

### 2.1 CM5 Carrier Board (v1r1)

| Component | Part | Interface | I2C Address |
|-----------|------|-----------|-------------|
| Processor | Raspberry Pi CM5 (BCM2712, Cortex-A76 × 4, 2.4 GHz) | — | — |
| CAN controller | MCP251863T-H/SS | SPI0, GPIO25 (INT) | — |
| IMU | BNO086 | I2C bus 1 | 0x4A |
| Current monitor (5V_MAIN) | INA260 | I2C bus 1 | 0x40 |
| Current monitor (3V3_AUX) | INA260 | I2C bus 1 | 0x41 |
| Camera 0 | CSI (payload) | MIPI CSI-2 | — |
| Camera 1 | CSI (star tracker) | MIPI CSI-2 | — |
| Storage | eMMC / SD | — | — |

I2C addresses are defined in `shared/include/bac/i2c_addrs.h` and must match
the carrier board schematic (bac-hardware).

> **Note:** The CM5 carrier board v1r1 has a single bacBus connector (Xp side)
> and a single MCP251863 CAN controller (CAN_1 only). CAN_2 failover is not
> available on this hardware revision.

> **Carrier v2r1 (planned):** the current sensing moves from the INA260 to an
> **INA228 + 20 mΩ Kelvin shunt** (bac-hardware #44). The **BNO086 IMU is
> retained**: it is an active part (the BNO055 is NRND), its CEVA SH-2 fusion is
> stronger, and its mag-independent rotation modes suit our magnetorquer-based
> detumble. It moves off I2C to **SPI or UART** to dodge the RP1 clock-stretching
> issue, and is read by an F´ component using CEVA's open-source SH-2 driver (no
> kernel driver needed). The MCP251863 CAN controller is unchanged (IRQ GPIO25,
> SPI0; CS TBD). See bac-hardware #44 (current sensing) and #46 (CAN hardening).

### 2.2 bacBus v4r1 Interconnect

The bacBus is a custom M.2 Key-M interconnect standard used for all
board-to-board communication in the BAC CubeSat stack. Version 4r1 (released
2026-03-11) introduces the following architecture:

**Inter-node communication — CAN only:**

| Signal | Pins | Type | Description |
|--------|------|------|-------------|
| CAN_1_H / CAN_1_L | 1, 2 | Differential | Primary CAN bus (500 kbps) |
| CAN_2_H / CAN_2_L | 5, 6 | Differential | Redundant CAN bus (automatic failover) |

> **Important:** bacBus v4r1 removed I2C and SPI from the interconnect.
> All inter-node communication uses CAN exclusively. I2C on the CM5 is
> local only (INA260, BNO086 on the carrier board itself).

**System control signals (active low unless noted):**

| Signal | Pin | Direction | Description |
|--------|-----|-----------|-------------|
| EPS_OK | 9 | EPS → all | High when main rails stable; low = shutdown imminent |
| SYNC_PULSE | 10 | OBC → all | System-wide timing reference (rising edge, 0.1–1 Hz) |
| SAFE_MODE | 11 | OBC → all | High = enter safe mode, shutdown non-essential functions |
| 3V3_AUX_EN | 12 | OBC → all | Indicates main rails unavailable, use AUX power |
| HDRM_EN | 13 | OBC → all | High = deploy hold-down release (30 min after BOOT) |
| RF_EN | 14 | OBC → all | High = enable RF comms (45 min after BOOT) |
| PAYLOAD_EN | 15 | OBC → all | High = enable payload operations (per bus) |

**Power rails:**

| Rail | Pins | Current (per bus) | Description |
|------|------|-------------------|-------------|
| 3V3_MAIN | 24–29 | 3A (6 × 0.5A) | Regulated 3.3V (enabled after EPS boot) |
| 3V3_AUX | 35 | 0.5A | Always-on auxiliary 3.3V (EPS bootstrap) |
| VBAT | 38–41 | 2A (4 × 0.5A) | Raw battery voltage (power delivery) |
| 5V_MAIN | 64–67 | 2A (4 × 0.5A) | Regulated 5V (enabled after EPS boot) |

**Safety signals:** RBF (pin 44), DEPLOY_SW_1 (pin 45), DEPLOY_SW_2 (pin 46).

### 2.3 Hardware Limitations (CM5 Carrier v1r1)

| Limitation | Impact | Resolution |
|------------|--------|------------|
| Single CAN controller (CAN_1 only) | No CAN_2 failover | Hardware limitation — single MCP251863 |
| Single bacBus connector (Xp only) | Cannot use bacBus B | Hardware limitation |
| BNO086 IMU not functional | No orientation telemetry | Suspected clock issue — TBD |
| CAN bus untested on carrier | CspBridge untested on target | Requires Yocto image + CM5 hardware |
| No GPIO connection to bacBus control signals | Cannot read EPS_OK, SYNC_PULSE, etc. | Hardware limitation — signals not routed to CM5 GPIO |

## 3. Software Stack

```
┌─────────────────────────────────────────────┐
│  BAC F' Components (CspBridge,              │
│  HkCollector, CamCapture)  [bac-fprime]     │
├─────────────────────────────────────────────┤
│  F Prime v4 Subtopologies                   │
│  (CdhCore, ComFprime, FileHandling)         │
├─────────────────────────────────────────────┤
│  F Prime OS Layer (POSIX)                   │
├─────────────────────────────────────────────┤
│  systemd: bac-sbc.service, networkd         │
│  [bac-fprime] [bac-net]                      │
├─────────────────────────────────────────────┤
│  Yocto Linux 6.x (ARM64) [meta-bac]         │
│  SocketCAN │ libcamera │ I2C │ SPI │ WiFi   │
│  RAUC A/B OTA (firmware/tryboot, no U-Boot) │
├─────────────────────────────────────────────┤
│  Raspberry Pi firmware bootloader           │
├─────────────────────────────────────────────┤
│  BCM2712 Hardware (CM5)                      │
└─────────────────────────────────────────────┘
```

The OS image, its boot path and the A/B OTA mechanism are described in
[section 10](#10-platform-boot-and-ota-meta-bac).

## 4. F Prime Component Descriptions

### 4.1 CspBridge (Priority 40)

Bridges CubeSat Space Protocol traffic between the CAN bus (MCU nodes)
and the F Prime component framework. Uses libcsp with SocketCAN backend.

- **RX path**: child task (`Os::Task`) blocks on `csp_accept()` → route by CSP port → deserialize → log/forward
- **TX path**: `sendCspPacket()` → `csp_connect()` → `csp_send()` via SocketCAN
- **Packet routing**: switch on destination port — heartbeat (8), HK (11), FDIR (17), power alert (16) — per `csp_ports.h`
- **FDIR**: tracks per-node heartbeat sequence numbers; emits NODE_LOST event on timeout
- **Conditional compilation**: `BAC_HAS_LIBCSP` guard — stub mode for native x86 builds
- **Stack size**: 64 KiB (handles libcsp worker thread)
- **FPP model**: commands (NOOP, RESET_COUNTERS), telemetry (rxCount, txCount, errCount, lastRxNode), events (CONNECTED, DISCONNECTED, PACKET_RX, PACKET_TX, ERROR, NODE_LOST), ports (schedIn, pingIn/pingOut)

### 4.2 HkCollector (Priority 50)

Collects housekeeping telemetry from:
- Local I2C sensors: INA260 × 2 (voltage, current, power), BNO086 (orientation, temp)
- MCU heartbeats and HK packets (forwarded by CspBridge)

Scheduled by the 1 Hz rate group. Publishes telemetry channels for downlink.

- **INA260 reads**: Linux I2C userspace API (`/dev/i2c-N`), registers 0x01 (current, 1.25 mA/LSB), 0x02 (voltage, 1.25 mV/LSB), 0x03 (power, 10 mW/LSB)
- **BNO086** (SH-2): read by an F´ component using CEVA's open-source SH-2 driver. On v1r1 it sits on I2C; v2r1 keeps the BNO086 but moves it to **SPI or UART** to avoid the RP1 clock-stretching issue. No kernel driver is required (the component talks to the part directly)
- **Conditional compilation**: `__linux__` guard for I2C syscalls
- **FPP model**: commands (NOOP, RESET, POLL_SENSORS), telemetry (mainVoltage/Current/Power, auxVoltage/Current/Power, imuQuat[W/X/Y/Z], imuTemp, mcuHbCount), events (SENSOR_READ_OK, SENSOR_READ_FAIL, MCU_HEARTBEAT_RX), ports (schedIn, pingIn/pingOut)

### 4.3 CamCapture (Priority 90)

Captures images from dual CSI cameras via libcamera. Triggered by ground
command or scheduled by the 0.1 Hz rate group.

- Stores images to `/cf/images/` as RAW sensor data
- Filename convention: `cam<id>_<epoch>_<seq>.raw`
- Creates storage directory on init if it does not exist
- Conditional compilation: `BAC_HAS_LIBCAMERA` guard
- Lower priority to avoid interfering with time-critical tasks
- **FPP model**: commands (CAPTURE, SET_CAMERA), telemetry (captureCount, lastCaptureTime, lastFileSize), events (CAPTURE_START, CAPTURE_COMPLETE, CAPTURE_FAIL), ports (schedIn, pingIn/pingOut)

### 4.4 Framework Components (via Subtopologies)

F Prime v4 provides reusable subtopologies that bundle related framework
components. The BacSbc deployment imports three subtopologies:

| Subtopology | Components Provided | Purpose |
|-------------|-------------------|---------|
| Svc.CdhCore | CommandDispatcher, CmdSequencer, EventManager, TlmSend, Health, ChronoTime, RateGroupDriver, RateGroups | Core C&DH services |
| Svc.ComFprime | FrameAccumulator, FprimeDeframer, FprimeRouter | Ground comm framing/deframing |
| Svc.FileHandling | FileDownlink, FileUplink, FileManager | On-board file operations |

Pattern specifiers auto-wire command, event, telemetry, time, and health
connections for all components (both subtopology-provided and custom).

## 5. Component Base ID Allocation

| Base ID | Component | Type |
|---------|-----------|------|
| (subtopology-managed) | CdhCore instances | Framework |
| (subtopology-managed) | ComFprime instances | Framework |
| (subtopology-managed) | FileHandling instances | Framework |
| 0x10100000 | CspBridge | BAC custom |
| 0x10101000 | HkCollector | BAC custom |
| 0x10102000 | CamCapture | BAC custom |

Framework component base IDs are managed internally by the subtopologies
and do not need explicit allocation. BAC custom component base IDs use
32-bit values as defined in `instances.fpp`.

## 6. Topology Connections

The deployment topology (`topology.fpp`) uses v4 subtopology imports and
pattern specifiers to define connections:

| Mechanism | Description |
|-----------|-------------|
| Pattern: command | Auto-wires command dispatch for all registered components |
| Pattern: event | Auto-wires event routing to EventManager |
| Pattern: telemetry | Auto-wires telemetry routing to TlmSend |
| Pattern: time | Auto-wires time source (ChronoTime) for all components |
| Pattern: health | Auto-wires health ping for all active components |
| Explicit: RateGroups | Connects rate group driver → rate groups → scheduled components |
| Explicit: Health | Connects health pings for BAC custom components (cspBridge, hkCollector, camCapture) |

Rate group schedule:
- **1 Hz**: hkCollector, cspBridge, health, fileDownlink, tlmSend, comQueue, cmdDisp
- **0.1 Hz**: camCapture, cmdSeq

## 7. Data Flow

```
                           bacBus v4r1 (CAN_1 primary, CAN_2 failover)
                                          │
MCU-1 ──CAN_1──┐                         │
MCU-2 ──CAN_1──┤── bacBus ──→ MCP251863 ──SPI──→ SocketCAN (can0) ──→ libcsp ──→ CspBridge
EPS   ──CAN_1──┘  (CAN_2 TBD)                                                       │
                                                                         F Prime Component Graph
                                                                                     │
                                                   ┌──────────────┬──────────────┬───┘
                                                   ▼              ▼              ▼
                                              HkCollector    CamCapture    ComFprime ──→ fprime-gds
```

> **Note:** The CM5 carrier board v1r1 only supports CAN_1 via a single
> MCP251863. CAN_2 failover is not available on this hardware.

## 8. Shared Headers

All CSP protocol definitions are in `shared/include/bac/`:

| Header | Contents |
|--------|----------|
| `node_ids.h` | CSP node addresses (SBC=1, MCU1=2, MCU2=3, EPS=4, GND=16) |
| `csp_ports.h` | CSP port assignments per TN-001 (HB=8, SYNC=9, TIME=10, HK=11, CMD=12, PARAM=13, FUNC=14, VERIFY=15, PWR_ALERT=16, FDIR=17, FILE=18) |
| `msg_defs.h` | Packed message structs (heartbeat 11B, basic HK 24B, full MCU HK 64B, FDIR 12B, time 10B, power alert 10B, telecommand 20B), enums |
| `i2c_addrs.h` | I2C device addresses (INA260 main 0x40, aux 0x41, BNO086 0x4A) and register addresses |

## 9. Ground Interface

F Prime provides an integrated ground data system (fprime-gds) that
connects to the deployment via the ComFprime subtopology components.

- **Uplink**: fprime-gds → FprimeDeframer → FprimeRouter → CommandDispatcher → target component
- **Downlink**: TlmSend/EventManager → FrameAccumulator → fprime-gds
- **File transfer**: FileUplink/FileDownlink ↔ fprime-gds file browser

The deployment uses `fprime` framing (not the default `space-packet-space-data-link`).
Launch GDS with: `fprime-gds --framing-selection fprime`

## 10. Platform, Boot and OTA (meta-bac)

The SBC runs a minimal Yocto Linux image (poky scarthgap, 5.0.x) built by the
`meta-bac` layer for `MACHINE = bac-cm5-carrier`. F Prime runs on top as a
systemd service. The whole platform is delivered and updated as an A/B image.

### 10.1 Image and kernel (meta-bac)

| Concern | Recipe / config | Notes |
|---------|-----------------|-------|
| Machine | `conf/machine/bac-cm5-carrier.conf` | derives `raspberrypi5.conf`; features, modules, DT overlays |
| CAN | `bac-can.cfg` + `dtoverlay=mcp251xfd` | `mcp251xfd` driver for the MCP251863 on SPI0, INT GPIO25 |
| Sensors | `bac-sensors.cfg` | `ina2xx` (INA260 ×2) on v1r1; v2r1 moves to INA228 + 20 mΩ shunt (bac-hardware #44) |
| Camera | `bac-camera.cfg` | `bcm2835-unicam` (V4L2) for the dual CSI cameras |
| SquashFS | `squashfs.cfg` | `CONFIG_SQUASHFS` so RAUC can mount plain bundles |
| Flight SW | `bac-fprime` (#77) | packages the prebuilt aarch64 BacSbc binary, autostarts via `bac-sbc.service` |
| Networking | `bac-net` (#78) | static IP on eth0, WiFi (wlan0, CYW43455/brcmfmac), can0 bring-up via systemd-networkd |

> **IMU driver note:** the carrier IMU is a CEVA **BNO086** (SH-2), and it is
> retained for v2r1 (active part vs the NRND BNO055, stronger CEVA SH-2 fusion,
> and mag-independent rotation modes for magnetorquer-based detumble). The
> machine currently autoloads the Bosch `bno055` module, which is the wrong
> driver: that autoload is removed, and the BNO086 is read by an F´ component
> using CEVA's open-source SH-2 driver, so no kernel driver is needed. On v1r1
> it is on I2C; v2r1 moves it to SPI or UART to avoid the RP1 clock-stretching
> issue (see §11, tracked in #86).

### 10.2 Boot architecture (Raspberry Pi firmware, no U-Boot)

U-Boot is **not** used on the CM5. On the BCM2712 it has no PCIe support (it
stalls enumerating the carrier NVMe), its console is on UART10, and it hangs at
the boot logo. Instead the Raspberry Pi firmware acts as the bootloader and
selects the active slot directly:

- `autoboot.txt` (`tryboot_a_b=1`) picks the boot partition; the one-shot
  `tryboot` flag (set via `vcmailbox`) selects the alternate slot for one boot.
- `config.txt` uses the `[boot_partition=N]` conditional to pick the per-slot
  kernel cmdline (`cmdline-a.txt` → `root=p5`, `rauc.slot=A`; `cmdline-b.txt`
  → `root=p6`, `rauc.slot=B`).

### 10.3 RAUC A/B OTA and rollback (#84)

Updates are delivered as RAUC bundles and installed into the inactive rootfs
slot, with automatic rollback on a failed boot.

Partition layout (`bac-cm5-rauc-fw.wks.in`):

| Part | Mount | Role |
|------|-------|------|
| p1 | /boot | firmware, autoboot.txt, cmdline-a/b |
| p2 / p3 | (fw_a / fw_b) | per-slot boot |
| p5 / p6 | / | rootfs slot A / slot B |
| p7 | /data | persistent state (survives updates) |

RAUC uses a custom `bootloader=custom` backend that reads/writes `autoboot.txt`
and arms the tryboot flag. Bundles are **plain** format (no dm-verity, which the
image lacks); the kernel ships SquashFS to mount them. The update flow:

```
rauc install <bundle>   # writes the inactive slot, arms tryboot
reboot                  # WARM reboot: firmware tryboots into the new slot
rauc status             # confirm "Booted from rootfs.1 (B)"
rauc status mark-good   # commit the slot; autoboot.txt flips permanently
```

On a successful boot `tryboot_a_b=1` makes the firmware commit the swap and the
previous slot is preserved for rollback. Persistent data lives in `/data`, so it
survives updates.

> **Important:** the tryboot flag is volatile and is cleared by a **cold
> power-cycle**. An update must be confirmed with a **warm reboot**, otherwise
> the board boots the old slot. Full design: `recipes-bac/rauc-rpi/README.md`.

The platform layer is split across PRs #76 (meta-bac + machine), #77 (bac-fprime
+ systemd), #78 (bac-net), #79 (reliable RTC-less boot) and #84 (RAUC OTA).

## 11. Open Items

- [ ] IMU driver: the machine autoloads the wrong `bno055` (Bosch) module for the BNO086, so the IMU is non-functional. Resolution: **keep the BNO086**, drop the `bno055` autoload, and read the part via an F´ component using CEVA's open-source SH-2 driver (no kernel driver). v2r1 moves it to SPI or UART to avoid I2C clock stretching (tracked in #86)
- [ ] `can0` does not enumerate on the CM5 yet: the `mcp251xfd` overlay is deployed to /boot but the controller does not probe, so CAN end-to-end is blocked (#71)
- [ ] Image format and compression strategy for CamCapture
- [ ] FDIR behavior when CspBridge loses CAN connectivity (NODE_LOST event exists, autonomous safing TBD)
- [ ] Watchdog timer configuration for F Prime process
- [ ] fprime-gds transport selection (TCP vs serial for ground link)
- [ ] Sensor addresses: v2r1 moves current sensing to INA228 (2 of its 16 addresses, TBD pending the v2 I2C bus map) and the BNO086 IMU off I2C to SPI/UART; refresh `i2c_addrs.h` and freeze the INA228 calibration constants once the bus map is assigned (bac-hardware #44)
- [ ] CspBridge → HkCollector data forwarding (typed F Prime port for MCU HK packets)
- [x] Validate v4 subtopology names and accessor syntax (Svc.CdhCore, Svc.ComFprime, etc.) — validated by the native and aarch64 builds
- [x] Validate autocoded function API (configureTopology, setBaseIds, etc.) — validated by the builds
- [ ] CAN_2 failover — not available (v1r1 has single MCP251863)
- [ ] bacBus control signals (EPS_OK, SYNC_PULSE, SAFE_MODE, HDRM_EN, RF_EN, PAYLOAD_EN) — not routed to CM5 GPIO on v1r1
- [ ] PAYLOAD_EN integration with CamCapture — blocked by missing GPIO routing

---

## Appendix A — Revision History

| Version | Date | Author | Changes |
|---------|------|--------|---------|
| 0.1.0 | 2026-03-04 | Gui (community) | Initial draft — component descriptions and topology |
| 0.2.0 | 2026-03-04 | Gui (community) | Added shared headers section, data flow diagram |
| 0.3.0 | 2026-03-05 | Gui (community) | Added hardware context table, I2C address references |
| 0.4.0 | 2026-03-06 | Gui (community) | Migrated to F Prime v4 patterns — subtopologies, v4 component names, pattern specifiers |
| 0.5.0 | 2026-03-07 | Gui (community) | Phase 1 validated (native build + fprime-gds, 12/12 tests). Added ToC, header fields, framing note, revision history |
| 0.6.0 | 2026-03-11 | Gui (community) | bacBus v4r1 conformance: hardware context expanded (dual CAN, control signals, power rails), CSP port numbers aligned to TN-001, open items for CAN_2 and GPIO signals |
| 0.7.0 | 2026-06-09 | Gui (community) | Added §10 Platform, Boot and OTA (meta-bac image, firmware/tryboot boot without U-Boot, RAUC A/B OTA + rollback); updated software-stack diagram; refreshed status and open items (BNO086 driver, can0 probe). Refs #76, #77, #78, #79, #84 |
| 0.8.0 | 2026-06-12 | Gui (community) | Folded in the v2r1 carrier peripheral decisions: IMU BNO086 → BNO055 over UART (drops the SH-2 driver gap and the I2C clock-stretching risk), current sensing INA260 → INA228 + 20 mΩ shunt, MCP251863 CAN unchanged (v2 hardening). Updated §2.1, §4.2, §10.1 and §11. Refs bac-hardware #44, #45, #46 |
| 0.9.0 | 2026-06-13 | Gui (community) | Reversed the IMU portion of 0.8.0: **keep the BNO086** instead of switching to the BNO055. Rationale: active part (BNO055 is NRND), stronger CEVA SH-2 fusion, and mag-independent rotation modes for magnetorquer-based detumble. Read via an F´ component using CEVA's open-source SH-2 driver (no kernel driver), moved to SPI/UART to avoid I2C clock stretching. INA228 and MCP251863 decisions unchanged. Refs #86, bac-hardware #46 |
