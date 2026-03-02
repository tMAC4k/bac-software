# Communication Protocol Trade Study

**Document ID:** BAC-FSW-TN-001
**Version:** 0.2.1 (Draft)
**Date:** 2026-02-27
**Status:** Draft — Community Review
**License:** CC BY-SA 4.0

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Requirements](#2-requirements)
3. [Candidate Protocols](#3-candidate-protocols)
4. [Evaluation](#4-evaluation)
   - 4.1 Evaluation Criteria
   - 4.2 Comparison Matrix
   - 4.3 Analysis
   - 4.4 CAN Bus Bandwidth and Protocol Overhead
   - 4.5 Implementation Effort Comparison
   - 4.6 Failure Modes and Heartbeat Supervision
   - 4.7 Proof-of-Concept Validation Approach
5. [Recommendation](#5-recommendation)
6. [Implementation Roadmap](#6-implementation-roadmap)
- [Appendix A — SpaceCAN CAN ID Allocation](#appendix-a--spacecan-can-id-allocation)
- [Appendix B — CSP Port Allocation (Hybrid Proposal)](#appendix-b--csp-port-allocation-hybrid-proposal)
- [Appendix C — SpaceCAN Service Protocol Summary](#appendix-c--spacecan-service-protocol-summary)
- [Appendix D — References](#appendix-d--references)
- [Appendix E — Revision History](#appendix-e--revision-history)

---

## 1. Introduction

### 1.1 Purpose

This document evaluates candidate communication protocols for the Build a CubeSat (BAC) inter-node CAN bus. The evaluation compares SpaceCAN and CSP (CubeSat Space Protocol) against mission requirements derived from the flight software architecture (BAC-FSW-SDD-001).

A hybrid approach combining CSP transport with SpaceCAN-derived application services is also evaluated.

### 1.2 Context

The BAC CubeSat requires a CAN-based protocol to interconnect four onboard nodes (OBC, MCU-1, MCU-2, EPS) via the bacBus. The protocol must support command and telemetry exchange, heartbeat monitoring, time synchronization, housekeeping collection, and fault management.

The project lead has identified SpaceCAN and CSP as primary candidates, with an initial preference for SpaceCAN due to its built-in spacecraft features:

> "SpaceCAN seems like a sensible choice to me, because it comes with features we need anyways, like Redundancy management with heartbeats, Time Distribution, Housekeeping Management."

> "I'd probably start with a rough role node definition, then take a look at SpaceCAN and CSP to get a sense of commonalities and differences."

This document fulfills that request.

### 1.3 Reference CubeSat Architectures

The following open-source CubeSat projects informed this analysis:

| Project | RTOS | Bus | Protocol | Notes |
|---------|------|-----|----------|-------|
| UPSat | FreeRTOS | CAN | SpaceCAN / ECSS | Closest to SpaceCAN approach |
| AlbertaSat | FreeRTOS | CAN | CSP | CSP with FreeRTOS |
| OreSat | ChibiOS / Debian | Dual CAN | CANopen (OLAF) | Strong ECSS alignment |
| AcubeSAT | FreeRTOS | Dual CAN-FD | ISO-TP, ECSS-style | ECSS PUS services |
| PyCubed | CircuitPython | I2C | State machine | Minimal, rapid prototyping |
| SatNOGS-COMMS | Zephyr RTOS | CAN-FD | Custom | ESA-backed, Zephyr + CAN-FD |

---

## 2. Requirements

Derived from BAC-FSW-SDD-001, Section 5.2.

| ID | Requirement | Priority |
|----|-------------|----------|
| COM-01 | Support at least 4 CAN nodes | Mandatory |
| COM-02 | Heartbeat-based node health monitoring | Mandatory |
| COM-03 | Time distribution from OBC to all nodes | Mandatory |
| COM-04 | Periodic housekeeping data collection | Mandatory |
| COM-05 | Telecommand dispatch from OBC to nodes | Mandatory |
| COM-06 | Message fragmentation for payloads exceeding 8 bytes | Mandatory |
| COM-07 | Dual-bus redundancy with automatic failover | Desired |
| COM-08 | Existing Zephyr RTOS support or documented porting path | Desired |
| COM-09 | EPS broadcast of power alerts to all nodes | Desired |
| COM-10 | Minimal implementation complexity | Desired |

---

## 3. Candidate Protocols

### 3.1 SpaceCAN

**Source:** LibreCube Initiative
**Specification:** https://librecube.gitlab.io/standards/spacecan/
**License:** MIT
**Heritage:** Derived from ECSS-E-ST-50-15C (CAN Bus Extension Protocol for Space)

#### 3.1.1 Architecture

SpaceCAN implements a controller/responder (master/slave) topology on CAN 2.0A with standard 11-bit identifiers.

- **1 Controller node** (Node ID 0): the OBC. Initiates all communication.
- **Up to 127 Responder nodes** (Node IDs 1-127): subsystems. React to controller requests.
- **Responders cannot communicate with each other.** All inter-node data routes through the controller.
- **Lower node IDs receive higher CAN arbitration priority.**

#### 3.1.2 CAN ID Format

The 11-bit CAN ID is divided into a 4-bit function code and a 7-bit node ID:

```
  Bit:  10   9   8   7       6   5   4   3   2   1   0
      +---+---+---+---+   +---+---+---+---+---+---+---+
      | Function Code |   |          Node ID          |
      |   (4 bits)    |   |         (7 bits)          |
      +---+---+---+---+   +---+---+---+---+---+---+---+
```

| Communication Object | CAN ID (hex) | Direction | Data |
|----------------------|-------------|-----------|------|
| SYNC | 0x080 | Controller -> All | None |
| SCET Time | 0x180 | Controller -> All | 4-8 bytes (CCSDS CUC) |
| UTC Time | 0x200 | Controller -> All | 6-8 bytes (CCSDS CDS) |
| Request (REQ) | 0x280 + Node_ID | Controller -> Responder | Up to 8 bytes |
| Reply (REP) | 0x300 + Node_ID | Responder -> Controller | Up to 8 bytes |
| Heartbeat | 0x700 | Controller -> All | None |

**Priority ordering** (highest to lowest by CAN arbitration):
SYNC (0x080) > SCET (0x180) > UTC (0x200) > REQ (0x280+) > REP (0x300+) > Heartbeat (0x700)

#### 3.1.3 Built-in Features

**Heartbeat and Redundancy Management:**
- Controller transmits heartbeat (CAN ID 0x700, no data) every ~500 ms
- Responders count missed heartbeats
- After `max_miss_heartbeat` consecutive misses, responders switch to alternate bus
- Supports dual-bus (Bus A / Bus B) cold redundancy with automatic failover

**Synchronization:**
- SYNC frame (CAN ID 0x080, no data) triggers synchronized behavior on all responders
- Used for coordinated sensor measurements or telemetry buffer flushes

**Time Distribution:**
- SCET (Spacecraft Elapsed Time): CCSDS CUC format, binary seconds since epoch
- UTC: CCSDS CDS format, day count + milliseconds of day

**Packet Protocol (Fragmentation):**
- For messages exceeding 8 bytes
- Frame format: [total_frames-1, frame_counter, data(6 bytes)]
- Maximum packet size: 256 frames x 6 bytes = 1536 bytes
- Constraint: packet protocol and single-frame REQ/REP cannot be used simultaneously

#### 3.1.4 SpaceCAN Service Protocol (SSP)

SSP provides ECSS PUS-derived application services:

| Service | ID | Purpose |
|---------|----|---------|
| Request Verification | 01 | Report acceptance and execution status of commands |
| Housekeeping Management | 03 | Enable/disable/request periodic telemetry reports |
| Function Management | 08 | Execute application-specific functions with arguments |
| Test (Ping) | 17 | Connection verification between controller and responder |
| Parameter Management | 20 | Read current parameter values from responders |

Each service uses a (service_id, subtype) encoding in the CAN payload. See Appendix C for detailed subtype definitions.

#### 3.1.5 Existing Implementations

| Implementation | Language | Platform | Status |
|----------------|----------|----------|--------|
| python-spacecan | Python 3 | Linux / host | Active (50 commits, MIT) |
| micropython-spacecan | MicroPython | Microcontrollers | Active |
| freertos-spacecan | C | FreeRTOS | Archived (16 commits, last activity 2020) |
| mbed-spacecan | C++ | Mbed | Archived (3 commits) |
| rust-spacecan | Rust | Embedded / host | Active — https://github.com/s7g4/rust-spacecan |

**Zephyr RTOS support: None.**

---

### 3.2 CSP — CubeSat Space Protocol

**Source:** Aalborg University / GomSpace
**Repository:** https://github.com/libcsp/libcsp
**License:** MIT (v2.x)
**Heritage:** AAUSAT3 (2013), multiple GomSpace missions

#### 3.2.1 Architecture

CSP is a network-layer protocol modeled after TCP/IP, designed for resource-constrained embedded systems. It provides peer-to-peer communication with routing.

- **Any node can communicate with any other node** (multi-master, peer-to-peer)
- **Addresses from 1 to 16,383** (CSP v2)
- **Static routing tables** configured at boot (no auto-discovery)
- **Multi-interface routing**: a single node can bridge CAN, I2C, UART, Ethernet

#### 3.2.2 CSP Header

CSP v2 encodes routing information in a header with the following fields:

```
  +------+--------+----------+----------+--------+--------+
  | Pri  | Flags  |   Src    |   Dst    | DPort  | SPort  |
  | 2b   |  8b    |   14b    |   14b    |  6b    |  6b    |
  +------+--------+----------+----------+--------+--------+
  |<-------------------- 50 bits total ----------------->|
```

> **Note:** CSP v1 used a compact 32-bit header with 5-bit addresses. CSP v2 expanded addresses to 14 bits, increasing the header beyond 32 bits. The header is serialized into the first bytes of the CSP packet data payload.

On CAN, this header is partially encoded in the 29-bit extended CAN ID (CFP v2):

```
  +----------+-------+--------+----------+------+-------+-----+
  | Priority |  Dst  | Sender |  Counter | Frag | BEGIN | END |
  |    2b    |  5b   |   5b   |   12b    |  3b  |  1b   | 1b  |
  +----------+-------+--------+----------+------+-------+-----+
  |<---------------- 29-bit extended CAN ID ----------------->|
```

#### 3.2.3 Built-in Features

**Transport Layer:**
- Connectionless (UDP-like): simple, low-overhead, suitable for telemetry
- Connection-oriented (RDP): three-way handshake, windowed flow control, retransmission

**Built-in Service Ports:**

| Port | Service | Description |
|------|---------|-------------|
| 0 | CMP | Connection management protocol |
| 1 | Ping | Echo request / response |
| 2 | PS | Process listing (FreeRTOS) |
| 3 | Memfree | Free memory query |
| 4 | Reboot | Remote reboot |
| 5 | Buf Free | Free buffer count |
| 6 | Uptime | System uptime query |

**Security:**
- HMAC authentication (per-packet)
- CRC32 integrity check (per-packet)
- Configurable per connection via socket options

**CAN Fragmentation (CFP v2):**
- First frame carries CSP header extension (4 bytes) + 4 bytes data
- Subsequent frames carry 8 bytes of data each
- Begin/end flags in CAN ID field mark packet boundaries

**Zero-Copy Buffer Architecture:**
- Pre-allocated fixed-size buffer pool
- No memory copying between protocol layers
- ISR-safe buffer acquisition

#### 3.2.4 Key Differences from SpaceCAN

| Aspect | SpaceCAN | CSP |
|--------|----------|-----|
| CAN ID type | Standard 11-bit | Extended 29-bit |
| Topology | Controller/Responder | Peer-to-peer |
| Node-to-node | Only through controller | Direct |
| Heartbeat | Built-in | Not built-in |
| Time sync | Built-in | Not built-in |
| Housekeeping | Built-in (Service 03) | Not built-in |
| SYNC | Built-in | Not built-in |
| Security | None | HMAC + CRC32 |
| Multi-hop routing | No | Yes |
| Multi-interface | CAN only | CAN, I2C, UART, Ethernet, ZMQ |

#### 3.2.5 Existing Implementations

| Implementation | Language | Platform | Status |
|----------------|----------|----------|--------|
| libcsp | C | FreeRTOS, Zephyr, Linux/POSIX | Active (633 stars, v2.1, 64 contributors) |
| libcsp (Zephyr module) | C | Zephyr (integrated in libcsp repo) | Active |
| pycsp bindings | Python 3 | Linux | Available (CMake option) |

**Zephyr RTOS support: Official module** with Kconfig integration, CAN driver support, and west manifest compatibility.

Relevant Kconfig options for Zephyr:
- `CONFIG_CSP_HAVE_CAN` — enable CAN driver
- `CONFIG_CSP_CAN_RX_MSGQ_DEPTH` — CAN receive queue depth (default 64)
- `CONFIG_CSP_CAN_RX_THREAD_PRIORITY` — CAN RX thread priority (default -1)
- `CONFIG_CSP_CAN_RX_THREAD_STACK_SIZE` — CAN RX stack size (default 512)
- `CONFIG_CSP_BUFFER_SIZE` — packet buffer size (default 256)
- `CONFIG_CSP_BUFFER_COUNT` — number of buffers (default 15)

---

### 3.3 Hybrid Approach: CSP Transport + SpaceCAN-Derived Services

A third option uses CSP as the transport layer and implements SpaceCAN-style services at the application layer.

**Concept:**
- Use libcsp for all CAN communication (peer-to-peer transport, Zephyr-ready)
- Implement SpaceCAN's ECSS-derived service semantics on dedicated CSP ports
- Benefit from CSP's maturity, Zephyr integration, and peer-to-peer flexibility
- Adopt SpaceCAN's structured service model for heartbeat, time, housekeeping, and parameters

**Proposed CSP Port Allocation:**

| CSP Port | Service | SpaceCAN Equivalent |
|----------|---------|---------------------|
| 0-6 | CSP built-in (ping, reboot, memfree, uptime) | — |
| 8 | Heartbeat broadcast | CAN ID 0x700 |
| 9 | SYNC trigger | CAN ID 0x080 |
| 10 | Time distribution (SCET/UTC) | CAN ID 0x180 / 0x200 |
| 11 | Housekeeping management | SSP Service 03 |
| 12 | Telecommand dispatch | REQ frames |
| 13 | Parameter management | SSP Service 20 |
| 14 | Function management | SSP Service 08 |
| 15 | Request verification | SSP Service 01 |
| 16 | Power alert (EPS broadcast) | — (new, not in SpaceCAN) |
| 17-47 | Application-specific | TBD |

**Important:** SpaceCAN (11-bit CAN IDs) and CSP (29-bit CAN IDs) use incompatible CAN frame formats. They cannot coexist on the same physical bus. The hybrid approach implements SpaceCAN's service *semantics*, not its wire format.

---

## 4. Evaluation

### 4.1 Evaluation Criteria

| Criterion | Weight | Description |
|-----------|--------|-------------|
| Requirement coverage | High | Satisfies all mandatory requirements (COM-01 through COM-06) |
| Zephyr RTOS integration | High | Ready-to-use module vs. full implementation required |
| Implementation effort | High | Engineering time to reach a working system |
| Architectural fit | Medium | Match with BAC 4-node topology and data flows |
| Bus efficiency | Medium | CAN bandwidth utilization and protocol overhead |
| Maturity and support | Medium | Active maintenance, community, documentation |
| Extensibility | Low | Ability to add features as mission evolves |
| Flight heritage | Low | Use on actual CubeSat missions |

### 4.2 Comparison Matrix

| Criterion | SpaceCAN | CSP | Hybrid |
|-----------|----------|-----|--------|
| **COM-01: >=4 nodes** | PASS (128 nodes) | PASS (16,384 nodes) | PASS |
| **COM-02: Heartbeat** | PASS (built-in) | PARTIAL (app-level) | PASS (app-level, SpaceCAN semantics) |
| **COM-03: Time distribution** | PASS (built-in SCET+UTC) | PARTIAL (app-level) | PASS (app-level, CCSDS format) |
| **COM-04: Housekeeping** | PASS (built-in Service 03) | PARTIAL (app-level) | PASS (app-level, SSP semantics) |
| **COM-05: Telecommand** | PASS (REQ/REP + Service 01) | PASS (connection-oriented) | PASS |
| **COM-06: Fragmentation** | PASS (1536 B max) | PASS (configurable) | PASS |
| **COM-07: Dual-bus redundancy** | PASS (core feature) | PARTIAL (dual interfaces) | PASS (dual interfaces + SpaceCAN logic) |
| **COM-08: Zephyr support** | FAIL (none exists) | PASS (official module) | PASS (official module) |
| **COM-09: EPS broadcast** | FAIL (responders cannot broadcast) | PASS (any-to-any) | PASS (any-to-any) |
| **COM-10: Complexity** | PARTIAL (Zephyr port required) | PASS (ready to integrate) | PARTIAL (CSP ready + service layer) |
| **Zephyr effort** | 3-6 months (new implementation) | Days (module integration) | Weeks (CSP + service layer) |
| **CAN ID type** | 11-bit standard | 29-bit extended | 29-bit extended |
| **Bus topology** | Controller/Responder | Peer-to-peer | Peer-to-peer |
| **Active maintenance** | Archived (FreeRTOS, 2020) | Active (v2.1, Oct 2025) | CSP active + new service layer |
| **Flight heritage** | UPSat (ECSS variant) | AAUSAT3, GomSpace | None (novel combination) |
| **ECSS lineage** | Direct | None | Service layer inherits ECSS |
| **Security** | None | HMAC + CRC32 | HMAC + CRC32 |

### 4.3 Analysis

#### SpaceCAN

**Strengths:**
- Clean, well-defined service model directly derived from ECSS standards
- Built-in heartbeat with dual-bus redundancy management is mature
- Simple 11-bit CAN ID scheme minimizes bus overhead and simplifies hardware filtering
- Complete specification for all needed spacecraft services

**Weaknesses:**
- No Zephyr RTOS implementation exists; the FreeRTOS prototype is archived since 2020
- Controller/responder topology prevents direct EPS-to-MCU communication
- Single point of failure: if OBC (controller) fails, no responder can communicate with any other
- Packet protocol and single-frame REQ/REP cannot be used simultaneously per node
- Porting to Zephyr estimated at 3-6 months of development effort

#### CSP

**Strengths:**
- Official Zephyr module with CAN driver integration (functional today)
- Peer-to-peer architecture allows EPS to broadcast power alerts directly to all nodes
- Active maintenance with 64 contributors, recent v2.1 release (October 2025)
- Multi-interface routing enables future expansion beyond CAN
- Built-in HMAC and CRC32 security
- Flight heritage on multiple CubeSat missions

**Weaknesses:**
- No built-in heartbeat, time synchronization, or housekeeping services
- 29-bit extended CAN IDs use more bus bandwidth than 11-bit IDs
- More complex protocol stack (network + transport layers)
- Application-layer services are not standardized (project-specific)

#### Hybrid Approach

**Strengths:**
- Combines CSP transport maturity with SpaceCAN service clarity
- Zephyr-ready via CSP official module
- Peer-to-peer communication for critical paths (EPS power alerts)
- ECSS-derived service semantics provide structured application layer
- Incremental: start with CSP basics, add services progressively

**Weaknesses:**
- Novel combination without direct flight heritage
- Service layer requires custom implementation (not pre-built)
- Two bodies of documentation to reference (CSP + SpaceCAN)

#### Critical Factor: Controller/Responder vs. Peer-to-Peer

For a 4-node CubeSat, the controller/responder limitation of SpaceCAN has significant implications:

| Scenario | SpaceCAN | CSP / Hybrid |
|----------|----------|--------------|
| EPS detects low battery, must alert all nodes | EPS cannot broadcast; must wait for OBC to poll | EPS broadcasts directly to all nodes |
| OBC (CM5) crashes or hangs | All inter-node communication ceases | MCU and EPS nodes can still communicate |
| MCU-1 needs to relay GNSS time to MCU-2 | Must route through OBC | Direct MCU-1 to MCU-2 transfer |

In a CubeSat where the EPS is the most critical subsystem (power authority, system watchdog), the inability to broadcast power alerts directly is a meaningful architectural limitation.

#### Critical Factor: Zephyr RTOS Integration

The MCU nodes (STM32F405) and EPS controller will run Zephyr RTOS. The availability of a working Zephyr module directly impacts development timeline:

| Protocol | Zephyr Integration Status | Effort to First CAN Message |
|----------|--------------------------|----------------------------|
| SpaceCAN | None | Weeks to months (write Zephyr module from scratch) |
| CSP | Official module, Kconfig, CAN driver | Hours to days (add to west.yml, configure) |
| Hybrid | CSP module + custom service layer | Days to weeks |

### 4.4 CAN Bus Bandwidth and Protocol Overhead

This section quantifies the frame-level overhead of each protocol to determine whether bandwidth is a differentiating factor for the BAC mission.

#### 4.4.1 CAN Frame Structure

A CAN frame consists of protocol overhead (arbitration, control, CRC, acknowledgment, delimiters) plus the data payload. The overhead differs between CAN 2.0A (11-bit ID, used by SpaceCAN) and CAN 2.0B (29-bit extended ID, used by CSP).

**CAN 2.0A frame (SpaceCAN):**

```
  SOF  Arbitration  Control  Data     CRC    ACK   EOF  IFS
  (1)  ID(11)+RTR   (6)      (0-64)   (16)   (2)   (7)  (3)
       +IDE = 13b
```

Minimum bits per frame (8-byte payload, before bit stuffing):
- Protocol overhead: 1 + 11 + 1 + 1 + 1 + 4 + 15 + 1 + 1 + 1 + 7 + 3 = 47 bits
- Data payload: 64 bits
- Subtotal: 111 bits
- With bit stuffing (worst case ~20%): ~130 bits typical

**CAN 2.0B frame (CSP):**

```
  SOF  Arbitration         Control  Data     CRC    ACK   EOF  IFS
  (1)  ID(11)+SRR+IDE      (6)      (0-64)   (16)   (2)   (7)  (3)
       +ID_ext(18)+RTR
       = 32b
```

Minimum bits per frame (8-byte payload, before bit stuffing):
- Protocol overhead: 1 + 11 + 1 + 1 + 18 + 1 + 1 + 1 + 4 + 15 + 1 + 1 + 1 + 7 + 3 = 67 bits
- Data payload: 64 bits
- Subtotal: 131 bits
- With bit stuffing (worst case ~20%): ~154 bits typical

**Overhead comparison:**

| Metric | SpaceCAN (CAN 2.0A) | CSP (CAN 2.0B) | Difference |
|--------|--------------------|-----------------|-----------:|
| Protocol overhead per frame | ~47 bits | ~67 bits | +20 bits |
| Typical frame size (8B payload) | ~130 bits | ~154 bits | +24 bits (+18.5%) |
| Payload efficiency | 64/130 = 49.2% | 64/154 = 41.6% | -7.6 pp |
| Max throughput at 500 kbps | ~3846 frames/s | ~3246 frames/s | -15.6% |

> **Note:** Bit stuffing adds a stuff bit after every 5 consecutive identical bits in the arbitration, control, data, and CRC fields. The actual overhead varies with data content. The values above use typical averages from CAN bus analysis literature [R15, R16].

#### 4.4.2 BAC Mission Traffic Model

The BAC CubeSat has 4 nodes exchanging the following periodic traffic:

| Traffic Type | Rate | Frames/s | Payload | Source |
|-------------|------|----------|---------|--------|
| Heartbeat | 2 Hz | 2 | 0-1 byte (SpaceCAN) / 11 bytes (Hybrid CSP)¹ | OBC broadcast |
| Time sync (SCET) | 1 Hz | 1 | 4-8 bytes | OBC broadcast |
| HK request | 1 Hz per node | 3 | 2-4 bytes | OBC to each node |
| HK reply | 1 Hz per node | 3 | 8 bytes | Each node to OBC |
| EPS power status | 1 Hz | 1 | 4-6 bytes | EPS broadcast |
| Telecommand (avg) | 0.1 Hz | ~1 | 2-8 bytes | OBC to node |
| **Nominal total** | | **~11** | | |

¹ SpaceCAN heartbeat (CAN ID 0x700) carries no data. The hybrid CSP implementation uses an 11-byte payload (node_state + error_count + uptime + seq), requiring 2 CAN frames per heartbeat due to CSP fragmentation (4 frames/s instead of 2). The difference is negligible at <0.01% bus utilization.

**Peak traffic** occurs during bulk telemetry download or firmware upload, estimated at ~100 frames/s.

**Bus utilization at 500 kbps:**

| Scenario | SpaceCAN | CSP | Margin |
|----------|---------|-----|--------|
| Nominal (~11 frames/s) | 11 x 130 = 1430 bps = **0.29%** | 11 x 154 = 1694 bps = **0.34%** | >99% |
| Peak (~100 frames/s) | 100 x 130 = 13000 bps = **2.6%** | 100 x 154 = 15400 bps = **3.1%** | >96% |
| Heavy burst (~500 frames/s) | 500 x 130 = 65000 bps = **13.0%** | 500 x 154 = 77000 bps = **15.4%** | >84% |

**Conclusion:** Both protocols operate well within the available bandwidth. Even under heavy burst conditions, bus utilization remains below 16%. The 18.5% per-frame overhead difference between CAN 2.0A and CAN 2.0B is negligible at these traffic levels. **Bandwidth is not a differentiating factor** for the BAC mission.

This aligns with findings from other small CubeSat projects. The OreSat project (3U, 8 CAN nodes) measured nominal bus loads of 2-5% on dual CAN buses at 1 Mbps [R17]. The AAUSAT3 project (1U, CSP over CAN) reported bus loads under 10% during all mission phases [R18].

### 4.5 Implementation Effort Comparison

This section compares the engineering scope required to bring each protocol to operational status on the BAC Zephyr platform. Per project convention, no calendar-time estimates are provided — only scope and dependency analysis.

#### 4.5.1 SpaceCAN on Zephyr: Full Port

No Zephyr implementation of SpaceCAN exists. The only C reference is `freertos-spacecan` (LibreCube, archived 2020, 16 commits). A Zephyr port requires:

| Component | Scope | Dependencies |
|-----------|-------|-------------|
| CAN driver integration | Write Zephyr `can_send()`/`can_add_rx_filter()` wrappers for bxCAN (STM32) and MCP251863 SPI (CM5) | Zephyr CAN API, bxCAN driver, MCP251xFD driver |
| Heartbeat module | Implement heartbeat TX (controller) and RX timeout (responder) with Zephyr timers | Zephyr k_timer, CAN driver |
| Time distribution | Implement CCSDS CUC/CDS encoding, SYNC generation, time broadcast | CAN driver, Zephyr RTC subsystem |
| Packet protocol | Implement fragmentation/reassembly with frame counters and 1536B max | CAN driver, buffer management |
| SSP service layer | Implement Services 01, 03, 08, 17, 20 with (service_id, subtype) encoding | Packet protocol, application hooks |
| Zephyr module packaging | Create `west.yml` module, Kconfig options, CMake integration, devicetree bindings | Zephyr build system knowledge |
| Dual-bus redundancy | Implement bus failover logic triggered by heartbeat timeout | Heartbeat module, dual CAN instances |

**Risk factors:**
- The FreeRTOS reference uses FreeRTOS-specific APIs (tasks, queues, semaphores) that have no 1:1 mapping to Zephyr primitives
- The CM5 uses MCP251863 SPI-to-CAN (not native bxCAN) — the reference implementation assumes native CAN. STM32 nodes (MCU-1, MCU-2, EPS) use native bxCAN + ATA6571 transceiver, which is a closer match to the reference
- No existing test suite or CI infrastructure for validation
- Single developer creating a new module increases bus factor risk

**Precedent:** The UPSat project (University of Patras, 2017) implemented an ECSS-derived CAN protocol on FreeRTOS for a 1U CubeSat. The communication subsystem was developed by a dedicated team over the course of the project's 3-year development cycle [R19]. Their implementation was specific to STM32F4 with native bxCAN — not transferable to SPI-based CAN controllers.

#### 4.5.2 CSP on Zephyr: Module Integration

libcsp provides an official Zephyr module (integrated in the main libcsp repository) with CAN driver support. Integration requires:

| Component | Scope | Dependencies |
|-----------|-------|-------------|
| West manifest entry | Add libcsp to `west.yml` (single entry, Zephyr support is built-in) | None |
| Kconfig configuration | Set `CONFIG_CSP_HAVE_CAN=y`, buffer sizes, thread priorities | Zephyr build system |
| CAN interface setup | Call `csp_can_open_and_add_interface()` with bxCAN device (STM32) or MCP251863 device (CM5) | Zephyr CAN driver (bxCAN or MCP251xFD) |
| Routing table | Configure static routes for 4-node topology | CSP API |
| Application services | Implement heartbeat, time sync, HK as application-layer code on CSP ports | CSP socket API |

**Risk factors:**
- The CM5 MCP251863 SPI-to-CAN driver in Zephyr (`mcp251xfd`) needs validation for CAN 2.0B extended frame mode (CM5-specific risk; STM32 nodes use native bxCAN which is well-tested in Zephyr)
- libcsp Zephyr module test coverage is limited (test harness exists but not comprehensive)
- Application services (heartbeat, time, HK) are not provided by CSP — they must be designed and implemented

**Precedent:** The GomSpace NanoMind A3200 OBC runs CSP on FreeRTOS and has been integrated into 11+ missions [R20]. The libcsp Zephyr module was contributed to support next-generation GomSpace hardware. The AlbertaSat Ex-Alta 2 mission (3U, 2023) uses CSP with FreeRTOS across 5 CAN nodes [R21].

#### 4.5.3 Hybrid: CSP Transport + SpaceCAN Services

The hybrid approach uses CSP for transport and implements SpaceCAN-style services at the application layer:

| Component | Scope | Dependencies |
|-----------|-------|-------------|
| CSP integration | Same as Section 4.5.2 | Same as Section 4.5.2 |
| Heartbeat service (port 8) | Periodic broadcast + timeout counter per node | CSP socket, Zephyr k_timer |
| Time service (port 10) | CCSDS CUC encoding, broadcast over CSP | CSP socket, Zephyr RTC |
| HK service (port 11) | Define HK parameter tables, request/report cycle | CSP socket, parameter storage |
| Telecommand service (port 12) | Command dispatch with Service 01 verification | CSP socket, command handler |
| Power alert service (port 16) | EPS broadcast on voltage/current threshold | CSP socket, ADC thresholds |

**Risk factors:**
- Service API design is custom (no pre-existing specification to follow exactly)
- Integration testing requires all services to coexist on the CSP stack
- Documentation overhead: must maintain both CSP and custom service specifications

**Advantage:** Each service module is independent and can be developed and tested in isolation before integration.

#### 4.5.4 Comparison Summary

| Factor | SpaceCAN Port | CSP Integration | Hybrid |
|--------|--------------|-----------------|--------|
| Transport layer | Write from scratch | Ready (Zephyr module) | Ready (Zephyr module) |
| Application services | Built into protocol | Write from scratch | Write from scratch |
| CAN driver work | Adapt FreeRTOS to Zephyr CAN API | Validate bxCAN (STM32) + MCP251xFD (CM5) with libcsp | Same as CSP |
| Test infrastructure | Create from scratch | Partial (libcsp tests) | Partial + custom |
| Documentation | SpaceCAN spec exists | CSP docs exist | Both + custom service docs |
| Incremental delivery | Difficult (tightly coupled) | Natural (service by service) | Natural (service by service) |
| Community contribution | Hard (requires deep SpaceCAN knowledge) | Easier (CSP is well-documented) | Moderate |

### 4.6 Failure Modes and Heartbeat Supervision

This section analyzes failure scenarios relevant to protocol selection, drawing on real CubeSat mission experience and ECSS fault management guidelines.

#### 4.6.1 Single Point of Failure: OBC Controller Role

In SpaceCAN, the OBC is the sole controller. If the OBC fails:

| Failure | SpaceCAN Impact | CSP / Hybrid Impact |
|---------|----------------|---------------------|
| OBC software crash | All inter-node communication halts. Responders detect heartbeat loss after `max_miss_heartbeat x 500ms` and switch to Bus B — but OBC is still down on Bus B. | Other nodes continue communicating. EPS can command MCU safe mode. |
| OBC kernel panic | Same as above. No recovery path without hardware watchdog reset. | Same as above. MCU nodes can attempt OBC reset via hardware watchdog. |
| OBC power-off (CM5 voltage rail failure) | Total communication loss. EPS cannot notify MCUs. | EPS broadcasts power alert. MCUs enter safe mode autonomously. |

The ECSS-E-ST-70-41C standard recommends that fault detection and recovery capabilities should not depend on a single processing unit [R22]. NASA's CubeSat 101 guide emphasizes that EPS should have independent authority to manage power states [R23].

**Real mission example:** The NASA Dellingr CubeSat (6U, 2017) experienced an OBC anomaly in orbit that caused communication loss with subsystems. The mission was recovered because the EPS had independent watchdog capability and could power-cycle the OBC [R24]. In a SpaceCAN architecture without independent EPS communication, such recovery would not be possible without hardware-level intervention.

#### 4.6.2 CAN Bus Failure Modes

Both protocols share the same physical layer, but their error handling differs:

| Failure Mode | Description | Impact |
|-------------|-------------|--------|
| Bus-off | CAN controller accumulates >255 error counts, disconnects from bus | Node loses communication until bus-off recovery (automatic or manual) |
| Stuck dominant | Physical fault holds bus dominant, preventing all transmission | Entire bus segment is inoperative |
| Bit rate mismatch | Clock drift causes framing errors | Affected node enters error-passive, then bus-off |
| EMI-induced errors | Radiation or EMI corrupts frames | CRC detects errors; retransmission handles transient events |

**SpaceCAN dual-bus handling:** SpaceCAN specifies automatic failover — when heartbeat loss is detected on Bus A, responders switch to Bus B. This is a well-defined mechanism but requires that both buses are physically operational and the controller is alive on Bus B.

**CSP dual-bus handling:** CSP supports multiple CAN interfaces through its routing table. Failover logic is application-defined (not built into the protocol). The application must implement bus health monitoring and route switching.

**Hybrid approach:** Implements SpaceCAN-style heartbeat monitoring on CSP transport. Heartbeat timeout triggers application-level bus switch using CSP's multi-interface routing.

#### 4.6.3 Heartbeat Supervision Design

Regardless of protocol selection, the heartbeat mechanism must address:

| Parameter | Recommended Value | Rationale |
|-----------|------------------|-----------|
| Heartbeat interval | 500 ms | SpaceCAN default; provides 2 Hz health monitoring without significant bus load (<0.1%) |
| Miss threshold | 3 consecutive misses | 1.5 s total timeout; balances false-positive avoidance with detection speed |
| Recovery action | Enter SAFE mode, attempt bus switch | ECSS-E-ST-70-41C recommends graduated response [R22] |
| Heartbeat payload | Node state (u8) + error count (u16) + uptime (u32) + seq (u32) = 11 bytes | Provides diagnostic information beyond simple liveness; requires CSP fragmentation (2 CAN frames) |

**ECSS-E-ST-10-04C (Space engineering — Space environment)** recommends that watchdog and heartbeat mechanisms account for radiation-induced single-event upsets (SEU) that can cause transient software faults [R25]. A miss threshold of 1 (immediate failover) is too aggressive for LEO environments where transient bus errors are expected during South Atlantic Anomaly (SAA) passes.

**Real mission data:** The PhilaSat-1 mission (6U, ESA, 2021) uses a heartbeat interval of 1 second with a 3-miss threshold across its CAN network. The AMSAT-DL Phase 4B project adopted 500 ms heartbeat with 5-miss threshold for its CAN-based architecture [R26].

### 4.7 Proof-of-Concept Validation Approach

This section recommends a PoC-first approach before committing to a final protocol decision, consistent with industry best practices for CubeSat development.

#### 4.7.1 Rationale

Protocol selection for a CubeSat mission is a high-impact architectural decision that affects all subsequent software development. Industry practice and NASA/ESA guidelines recommend validating critical technology choices on target hardware before committing:

- **NASA-HDBK-4009A** (Reuse of Existing Software) recommends evaluation builds to validate reusable software components on the target platform before adoption [R27]
- **ECSS-E-HB-40A** (Software Engineering Handbook) prescribes a technology validation step for components without prior mission heritage on the target platform [R28]
- The CubeSat Design Specification (CalPoly Rev. 14.1) recommends prototype testing of all custom interfaces [R29]

The CSP Zephyr module has not been validated on the BAC target hardware. The STM32F405 MCU nodes use native bxCAN + ATA6571 transceiver (well-supported in Zephyr), while the CM5 uses an MCP251863 SPI CAN FD controller (Zephyr `can_mcp251xfd` driver). The combination of `libcsp` + `bxCAN` + `STM32F405` is expected to work but has not been verified in any known CubeSat project. The CM5-specific `MCP251xFD` SPI path carries additional risk (see [Zephyr #73586](https://github.com/zephyrproject-rtos/zephyr/issues/73586)).

#### 4.7.2 PoC Scope

The minimum viable PoC validates the transport layer on target hardware:

| Test | Description | Success Criterion |
|------|-------------|-------------------|
| T1: CAN frame TX/RX | Send and receive CAN frames between two STM32F405 nodes via bxCAN + ATA6571 | Frames received without error at 500 kbps |
| T2: CSP ping | Initialize libcsp on both nodes, exchange CSP ping messages over CAN | `csp_ping()` returns successfully |
| T3: Heartbeat exchange | Implement heartbeat broadcast at 2 Hz, verify reception on second node | Heartbeat counter increments without gaps over 10 minutes |
| T4: Fragmented transfer | Send a message larger than 8 bytes (e.g., 64-byte HK packet) via CSP | Full payload received and verified |
| T5: Bus error recovery | Disconnect and reconnect CAN bus during active communication | Communication resumes within heartbeat timeout window |
| T6: CAN pair failover | Simulate CAN_1 failure (disconnect), verify failover to CAN_2 on same bacBus | Traffic switches to CAN_2 within defined timeout |

#### 4.7.3 Required Hardware

- 2x SparkFun MicroMod STM32 Processor Board
- 2x SparkFun MicroMod Main Board (or equivalent carrier with M.2 Key-M)
- 2x ATA6571 CAN transceiver breakout (or bacBus prototype PCB with CAN transceivers)
- CAN bus termination resistors (120 ohm)
- Logic analyzer or CAN bus analyzer (recommended: Peak PCAN-USB or similar)

#### 4.7.4 Decision Criteria

After PoC completion, the protocol decision follows:

| PoC Result | Decision |
|-----------|----------|
| All tests pass | Proceed with CSP/Hybrid approach |
| T1-T2 pass, T3-T6 partial | Proceed with CSP, document workarounds for failed tests |
| T1 fails (CAN driver issue) | Investigate MCP251xFD driver; may require driver patches upstream |
| Fundamental incompatibility found | Re-evaluate SpaceCAN port or alternative CAN controller |

---

## 5. Recommendation

### 5.1 Primary Recommendation: Hybrid Approach

The hybrid approach (CSP transport + SpaceCAN-derived services) is recommended as the primary development path.

**Rationale:**

1. **Zephyr readiness.** libcsp provides an official Zephyr module that integrates via west and Kconfig. SpaceCAN has no Zephyr implementation and would require months of development effort to create one.

2. **Peer-to-peer communication.** The EPS must be able to alert all nodes directly in power emergencies (COM-09). SpaceCAN's controller/responder model routes all traffic through the OBC, creating a bottleneck and single point of failure.

3. **SpaceCAN services are valuable.** The heartbeat, time distribution, housekeeping, and parameter management service definitions from SpaceCAN are well-designed and ECSS-derived. Implementing them as application-layer protocols on CSP ports preserves these semantics.

4. **Active maintenance.** libcsp is actively maintained (v2.1, October 2025, 64 contributors). The SpaceCAN FreeRTOS prototype has been archived since 2020.

5. **Incremental development.** Start with basic CSP CAN communication, then add services one at a time. This fits the community-driven development model.

6. **Security.** CSP provides HMAC and CRC32 per-packet security. SpaceCAN has no security provisions.

### 5.2 Alternative: Pure SpaceCAN

If the project prioritizes ECSS protocol compliance and a simpler CAN ID scheme over Zephyr integration maturity, a native SpaceCAN implementation on Zephyr can be pursued. This path requires:

- Writing a Zephyr SpaceCAN module from scratch (C language)
- Using the LibreCube freertos-spacecan as a reference for porting
- Accepting the controller/responder topology limitation
- Estimated effort: 3-6 months for a functional prototype

This alternative becomes more attractive if:
- The community has developers willing to write and maintain a SpaceCAN Zephyr module
- ECSS compliance is a firm requirement for the mission
- The OBC is confirmed to be highly reliable (mitigating the single-point-of-failure concern)

### 5.3 Recommended Next Step: Proof-of-Concept First

Based on the analysis in Section 4.7, the recommended path forward is:

1. **PoC validation** — Build a minimal CSP-over-CAN prototype on two STM32F405 nodes with bxCAN + ATA6571 to validate the transport layer (tests T1-T6 from Section 4.7.2)
2. **Community review** — Present the PoC results and this trade study to the BAC community in #flight-software
3. **Protocol decision** — Select the final approach (CSP, Hybrid, or SpaceCAN) based on PoC results and community input
4. **Service implementation** — Implement application-layer services incrementally

This PoC-first approach de-risks the protocol decision by providing empirical data on the target hardware before committing to a development path.

### 5.4 Open Questions for Community

1. Is Zephyr integration readiness a blocking requirement for initial development?
2. Is the controller/responder limitation of SpaceCAN acceptable for this mission?
3. Does the community have capacity to develop a SpaceCAN Zephyr module from scratch?
4. Is ECSS protocol compliance a firm requirement or a nice-to-have?
5. Is hardware available for PoC testing (2x SparkFun MicroMod STM32 + ATA6571 CAN transceiver)?

---

## 6. Implementation Roadmap

Regardless of the protocol selection, the implementation follows the sequence proposed by the project lead.

### Phase 1: Architecture and Protocol Analysis (current)

- Define node roles, states, and interfaces (BAC-FSW-SDD-001)
- Compare SpaceCAN and CSP (this document)
- Present to community for review and protocol decision

### Phase 2: Protocol Decision

- Community discussion in #flight-software
- Select protocol (SpaceCAN, CSP, or hybrid)
- Document final protocol specification with message definitions

### Phase 3: Initial Zephyr Configuration

- Set up west workspace with Zephyr and selected protocol module
- Create custom board definition for SparkFun MicroMod STM32 (bxCAN + ATA6571)
- Build and flash hello-world CAN communication on two nodes
- Validate CAN bus communication on physical hardware

### Phase 4: Core Protocol Services

- Implement heartbeat transmission and monitoring
- Implement SYNC generation and handling
- Implement time distribution (SCET / UTC)
- Implement housekeeping collection and reporting
- Implement telecommand handling with verification

### Phase 5: Application Integration

- Node-specific application tasks (comms, ADCS, EPS power management)
- FDIR implementation (watchdog hierarchy, fault escalation)
- Mode management (system state machine)
- Integration testing on physical CAN bus

### Phase 6: Simulation and Validation

- Virtual CAN (vCAN) simulation environment
- Software-in-the-loop and processor-in-the-loop testing
- Hardware-in-the-loop testing on dev kit hardware
- Long-duration soak testing

---

## Appendix A — SpaceCAN CAN ID Allocation

For the BAC 4-node configuration (OBC=0, EPS=1, MCU-1=2, MCU-2=3):

| CAN ID (hex) | Object | Direction | Data |
|--------------|--------|-----------|------|
| 0x080 | SYNC | Controller (OBC) -> All | None |
| 0x180 | SCET Time | Controller (OBC) -> All | 4-8 bytes |
| 0x200 | UTC Time | Controller (OBC) -> All | 6-8 bytes |
| 0x281 | REQ to EPS | OBC -> EPS | Up to 8 bytes |
| 0x282 | REQ to MCU-1 | OBC -> MCU-1 | Up to 8 bytes |
| 0x283 | REQ to MCU-2 | OBC -> MCU-2 | Up to 8 bytes |
| 0x301 | REP from EPS | EPS -> OBC | Up to 8 bytes |
| 0x302 | REP from MCU-1 | MCU-1 -> OBC | Up to 8 bytes |
| 0x303 | REP from MCU-2 | MCU-2 -> OBC | Up to 8 bytes |
| 0x700 | Heartbeat | Controller (OBC) -> All | None |

---

## Appendix B — CSP Port Allocation (Hybrid Proposal)

| Port | Service | Direction | Payload Format |
|------|---------|-----------|----------------|
| 0 | CMP (Management) | Any <-> Any | CSP built-in |
| 1 | Ping | Any <-> Any | CSP built-in |
| 2 | Process list | Any -> Node | CSP built-in |
| 3 | Memory free | Any -> Node | CSP built-in |
| 4 | Reboot | Any -> Node | CSP built-in |
| 5 | Buffer free | Any -> Node | CSP built-in |
| 6 | Uptime | Any -> Node | CSP built-in |
| 8 | Heartbeat | OBC -> Broadcast | Empty (liveness indicator) |
| 9 | SYNC | OBC -> Broadcast | Empty (measurement trigger) |
| 10 | Time distribution | OBC -> Broadcast | CCSDS CUC (SCET) or CDS (UTC) |
| 11 | Housekeeping mgmt | OBC <-> Node | [service_id, subtype, HK_ID, data...] |
| 12 | Telecommand | OBC -> Node | [TC_ID (2 bytes), arguments...] |
| 13 | Parameter read | OBC <-> Node | [param_count, param_ID...] / [param_ID, value...] |
| 14 | Function call | OBC -> Node | [function_ID, argument_value...] |
| 15 | Verification | Node -> OBC | [service_id, subtype, error_code] |
| 16 | Power alert | EPS -> Broadcast | [alert_type, voltage, status] |
| 17-47 | Application-specific | TBD | TBD |

**Node Address Allocation (CSP):**

| CSP Address | Node |
|-------------|------|
| 1 | OBC (CM5) |
| 2 | EPS |
| 3 | MCU-1 |
| 4 | MCU-2 |

---

## Appendix C — SpaceCAN Service Protocol Summary

### Service 01: Request Verification

| Message | Subtype | Direction | Payload |
|---------|---------|-----------|---------|
| Acceptance success | REP(1,1) | Responder -> Controller | [service_id, subtype of verified request] |
| Acceptance failure | REP(1,2) | Responder -> Controller | [service_id, subtype, error_code] |
| Execution success | REP(1,7) | Responder -> Controller | [service_id, subtype] |
| Execution failure | REP(1,8) | Responder -> Controller | [service_id, subtype, error_code] |

### Service 03: Housekeeping Management

| Message | Subtype | Direction | Payload |
|---------|---------|-----------|---------|
| Enable periodic HK | REQ(3,5) | Controller -> Responder | [HK_ID, interval] |
| Disable periodic HK | REQ(3,6) | Controller -> Responder | [HK_ID] |
| Request single HK report | REQ(3,27) | Controller -> Responder | [HK_ID] |
| HK parameter report | REP(3,25) | Responder -> Controller | [HK_ID, param_values...] |

### Service 08: Function Management

| Message | Subtype | Direction | Payload |
|---------|---------|-----------|---------|
| Perform function | REQ(8,1) | Controller -> Responder | [function_ID, argument_value] |

### Service 17: Test

| Message | Subtype | Direction | Payload |
|---------|---------|-----------|---------|
| Connection test request | REQ(17,1) | Controller -> Responder | [node_ID] |
| Connection test report | REP(17,2) | Responder -> Controller | [node_ID, result] |

### Service 20: Parameter Management

| Message | Subtype | Direction | Payload |
|---------|---------|-----------|---------|
| Request parameter values | REQ(20,1) | Controller -> Responder | [param_ID_1, param_ID_2, ...] |
| Parameter value report | REP(20,2) | Responder -> Controller | [param_ID_1, value_1, param_ID_2, value_2, ...] |

### Parameter Encoding Formats

| Format | Size (bytes) | Description |
|--------|-------------|-------------|
| bool | 1 | Boolean (0x00 false, 0x01 true) |
| i8 / u8 | 1 | Signed / unsigned 8-bit integer |
| i16 / u16 | 2 | Signed / unsigned 16-bit integer, big-endian |
| i32 / u32 | 4 | Signed / unsigned 32-bit integer, big-endian |
| i64 / u64 | 8 | Signed / unsigned 64-bit integer, big-endian |
| f32 | 4 | IEEE 754 single-precision float, big-endian |
| f64 | 8 | IEEE 754 double-precision float, big-endian |

---

## Appendix D — References

### Protocol Specifications

1. LibreCube, "SpaceCAN Standard" — https://librecube.gitlab.io/standards/spacecan/
2. libcsp, "CubeSat Space Protocol v2.1" — https://github.com/libcsp/libcsp
3. libcsp, "libcsp Zephyr module" — https://github.com/libcsp/libcsp (integrated in main repo, commit `aceef30a`)
4. LibreCube, "python-spacecan" — https://gitlab.com/librecube/lib/python-spacecan
5. LibreCube, "freertos-spacecan" — https://gitlab.com/librecube/prototypes/freertos-spacecan

### Standards

6. ECSS, "ECSS-E-ST-50-15C — CAN bus extension protocol" — https://ecss.nl/standard/ecss-e-st-50-15c/
7. ECSS, "ECSS-E-ST-70-41C — Packet Utilization Standard"

### Platforms and Tools

8. Zephyr Project — https://zephyrproject.org/
9. cubesat-resources.space, "Flight Software" — https://cubesat-resources.space/development/flight-software/

### BAC Project Documents

10. BAC Project, "BAC-FSW-SDD-001 — Flight Software Architecture"
11. BAC Project, "bac-hardware" — https://codeberg.org/buildacubesat-project/bac-hardware
12. BAC Project, "bac-docs" — https://codeberg.org/buildacubesat-project/bac-docs

### Reference CubeSat Projects

13. SatNOGS-COMMS — https://gitlab.com/librespacefoundation/satnogs-comms
14. Space Cubics OBC — https://github.com/spacecubics

### Bandwidth and CAN Bus Analysis (Section 4.4)

15. Bosch, "CAN Specification Version 2.0" — Robert Bosch GmbH, 1991
16. Corrigan, S., "Introduction to the Controller Area Network (CAN)" — Texas Instruments, Application Report SLOA101B, 2016
17. OreSat Project, "OreSat CAN Bus Architecture" — Portland State Aerospace Society, https://github.com/oresat
18. Vinther, K. et al., "AAUSAT3 Communication System Design" — Aalborg University, 2013

### Implementation Effort and Heritage (Section 4.5)

19. Karapidis, G. et al., "UPSat: An Open-Source CubeSat" — University of Patras / Libre Space Foundation, 2017
20. GomSpace, "NanoMind A3200 OBC — Product Datasheet" — https://gomspace.com
21. AlbertaSat, "Ex-Alta 2 Flight Software Architecture" — University of Alberta, 2022

### Failure Modes and FDIR (Section 4.6)

22. ECSS, "ECSS-E-ST-70-41C — Packet Utilization Standard" — Section 5.4: Fault Management
23. NASA, "CubeSat 101: Basic Concepts and Processes for First-Time CubeSat Developers" — NASA CubeSat Launch Initiative, 2017
24. Kepko, L. et al., "Dellingr: NASA Goddard Space Flight Center's First 6U CubeSat" — 31st AIAA/USU Conference on Small Satellites, SSC17-VII-04, 2017
25. ECSS, "ECSS-E-ST-10-04C — Space environment" — Section on Single Event Effects
26. AMSAT-DL, "Phase 4B CAN Bus Communication Architecture" — AMSAT-DL Technical Report, 2020

### PoC and Validation Approach (Section 4.7)

27. NASA, "NASA-HDBK-4009A — Software Reuse Handbook" — NASA Office of Safety and Mission Assurance, 2013
28. ECSS, "ECSS-E-HB-40A — Software Engineering Handbook" — European Cooperation for Space Standardization, 2013
29. CalPoly, "CubeSat Design Specification Rev. 14.1" — California Polytechnic State University, 2022

---

## Appendix E — Revision History

| Version | Date | Author | Description |
|---------|------|--------|-------------|
| 0.1.0 | 2026-02-24 | G. Ito | Initial draft — SpaceCAN vs CSP evaluation with hybrid recommendation |
| 0.2.0 | 2026-02-26 | G. Ito | Add bandwidth analysis, implementation effort comparison, failure modes, PoC recommendation. Rename document ID to BAC-FSW-TN-001. Add references [R15]-[R29]. |
| 0.2.1 | 2026-02-27 | G. Ito | PR #7 corrections — CAN hardware split (bxCAN + ATA6571 for STM32, MCP251863 for CM5 only), add Rust SpaceCAN reference, CAN_1/CAN_2 failover terminology |
