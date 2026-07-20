# BacSbc::CspBridge

CSP-to-F-Prime protocol bridge. Connects the spacecraft CAN bus to the F
Prime component graph in both directions, with all CSP transport served by
the [Roci.CspInterface](../../CspInterface/docs/sdd.md) driver over ports:

- **RX**: packets delivered on `cspRecv` route by CSP port: heartbeat (8),
  housekeeping (11), power alerts (16) and FDIR alerts (17). The 64-byte
  `bac_mcu_hk_pkt` decodes into a per-node `NodeHk` telemetry channel
  (`mcu1Hk` / `mcu2Hk` / `epsHk`).
- **TX**: F Prime commands drive the MCU services defined in
  `shared/include/bac/` through `cspSend` / `cspTransact`: telecommands
  (port 12, with the `bac_cmd_resp` acknowledgement read on the same
  connection), time distribution (port 10), SYNC triggers (port 9) and
  parameter reads (port 13).

All wire formats come from the shared `bac/msg_defs.h`, so the encode/decode
on this side is byte-for-byte the same struct the MCU firmware uses. The FPP
enums (`McuNode`, `McuCmdId`, `McuParamId`) are pinned to the C enums with
compile-time asserts in `CspBridge.cpp`.

## Autonomy

- **Heartbeat-loss FDIR**: the 1 Hz `schedIn` tick scans the tracked nodes
  (MCU1, MCU2, EPS). A node that has been seen and then stays silent past
  `HEARTBEAT_TIMEOUT_S` latches one `NODE_LOST` event; the next heartbeat
  fires `NODE_RECOVERED`. The `aliveNodes` channel is a bitmask (bit n = CSP
  node n alive).
- **Automatic time sync**: alive nodes get the SBC clock as a `bac_time_msg`
  right after their first heartbeat (a freshly-booted MCU has its RTC set
  within seconds) and every `TIME_SYNC_INTERVAL_S` thereafter. Time is never
  sent while the SBC clock is below the shared `BAC_TIME_EPOCH_MIN` floor
  (i.e. not yet NTP/GNSS-disciplined); the MCU side enforces the same floor.

## Port Descriptions

| Name | Description |
|---|---|
| `schedIn` | 1 Hz tick: heartbeat-loss scan, automatic time sync, telemetry |
| `cspSend` (out) | One-way CSP send through the Roci.CspInterface driver |
| `cspTransact` (out) | Round-trip CSP transaction through the driver |
| `cspRecv` (in, guarded) | Packets delivered by the driver receive task |
| `pingIn` / `pingOut` | Svc.Health liveness |

## Commands

| Name | Description |
|---|---|
| `RESET_COUNTERS` | Reset the rx/tx/err counters |
| `SEND_MCU_CMD(node, cmdId, arg0, arg1)` | Send a `bac_cmd_msg` telecommand and wait for the `bac_cmd_resp` echo; the F Prime command completes OK only when the MCU reports status 0, so sequences stop at a refused step |
| `SET_MCU_TIME(node)` | Send the SBC clock (fire and forget, floor-gated) |
| `SEND_MCU_SYNC(node)` | SYNC trigger; the node answers with a fresh HK snapshot |
| `READ_MCU_PARAM(node, paramId)` | Read one MCU configuration parameter; the value surfaces in `MCU_PARAM_VALUE` |

## Events

| Name | Description |
|---|---|
| `PACKET_RX` / `PACKET_TX` | Per-packet diagnostics (raw bus addresses) |
| `ERROR` | Protocol errors (short/malformed packets, send failures) |
| `NODE_LOST` / `NODE_RECOVERED` | Heartbeat-loss FDIR edges |
| `MCU_CMD_ACK` / `MCU_CMD_NO_REPLY` | Telecommand acknowledgement / timeout |
| `MCU_TIME_SENT` / `MCU_TIME_SKIPPED` | Time distribution (skip = SBC clock below floor, throttled) |
| `MCU_SYNC_SENT` | SYNC trigger sent |
| `MCU_PARAM_VALUE` / `MCU_PARAM_READ_FAIL` / `MCU_PARAM_NO_REPLY` | Parameter read outcomes |

## Telemetry

| Name | Description |
|---|---|
| `rxCount` / `txCount` / `errCount` / `lastRxNode` | Bridge counters |
| `aliveNodes` | Bitmask of nodes with a live heartbeat |
| `mcu1Hk` / `mcu2Hk` / `epsHk` | Decoded 64-byte MCU housekeeping, one channel per node |

## Unit Tests

Run with `fprime-util check` (native).

| Name | Description |
|---|---|
| `WireFormat.BuildersAndParsers` | Builders/parsers byte-for-byte against `bac/msg_defs.h`, including echo validation and the epoch floor |
| `Decode.HkPerNodeChannels` | 64-byte HK decode and per-node channel routing |
| `Decode.ShortPackets` | Undersized packets rejected on every port, `errCount` bumped |
| `Fdir.HeartbeatLossRecovery` | NODE_LOST latch after silence, NODE_RECOVERED edge, `aliveNodes` |
| `Uplink.SendMcuCmdOk` | Byte-exact `bac_cmd_msg` on the bus, ack event, OK response |
| `Uplink.SendMcuCmdRefused` | Negative echoed status fails the F Prime command |
| `Uplink.SendMcuCmdNoReply` | Timeout and wrong-echo replies both report `MCU_CMD_NO_REPLY` |
| `Uplink.SetMcuTimeOk` | Byte-exact `bac_time_msg`, `MCU_TIME_SENT` |
| `Uplink.SetMcuTimeBelowFloor` | Below-floor clock sends nothing and fails the command |
| `Uplink.AutoTimeSync` | First-heartbeat sync, then quiet within the interval |
| `Uplink.SendMcuSync` | SYNC trigger on port 9; send failure fails the command |
| `Uplink.ReadMcuParam` | Value, `-ENOENT` refusal and no-reply paths |

## Change Log

| Date | Description |
|---|---|
| 2026-07-16 | CSP transport moved behind the Roci.CspInterface driver |
| 2026-07-13 | Uplink (commands/time/SYNC/param), heartbeat-loss FDIR, unit tests |
| | Initial Draft |
