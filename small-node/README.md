# Small Node — MCU Firmware

Zephyr-based flight software for the small (STM32F405) nodes of the Build a
CubeSat project.

## Status

The EPS node application is code-complete and boots on the EPS Main Board v2r3.
It implements power-rail control, the BQ25306 charger, NOMINAL/SAFE mode with
autonomous FDIR recovery, telecommands, parameter read, RTC time distribution,
housekeeping, the external watchdog, and a bench interface (Zephyr shell plus
CSP-over-UART). Bench validation on the powered board is in progress (issue #96).

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [Flight Software Architecture](docs/BAC-FSW-SDD-001.md) | BAC-FSW-SDD-001 | Node roles, operating modes, communication, FDIR |
| [Protocol Trade Study](docs/BAC-FSW-TN-001.md) | BAC-FSW-TN-001 | SpaceCAN vs CSP evaluation and recommendation |
| [PoC Test Procedure](docs/BAC-FSW-TP-001.md) | BAC-FSW-TP-001 | Hardware setup, build instructions, test procedures |
| [PoC Test Report](docs/BAC-FSW-TR-001.md) | BAC-FSW-TR-001 | CSP over CAN PoC results (T1-T5) |
| [Code Quality Guide](docs/BAC-FSW-QA-001.md) | BAC-FSW-QA-001 | Coding standards (MISRA-C, CERT-C, JPL), static analysis, hooks |
| [Renode MCU Simulation](renode/README.md) | — | Platform, scripts, and Robot Framework tests for hardware-free simulation |

## Development Sequence

1. ~~Architecture definition~~ — complete (SDD-001 v0.4.0)
2. ~~Protocol decision~~ — CSP over redundant CAN with BAC-defined services (TN-001 v0.2.1)
3. ~~Zephyr workspace + PoC validation~~ — complete (T1-T5, see TP-001 / TR-001)
4. ~~Protocol implementation~~ — complete (heartbeat, time sync, housekeeping, telecommand, parameters, SYNC)
5. ~~Application integration~~ — complete (EPS power control, FDIR, NOMINAL/SAFE mode management)
6. **Bench validation** (current) — power, safe mode, RTC, alerts and commands on v2r3 (issue #96)
7. **Simulation and testing** — Renode (MCU), vCAN, SIL, HIL, dev kit
