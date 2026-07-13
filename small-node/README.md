# Flight Segment

Zephyr-based flight software for the Build a CubeSat project.

## Status

PoC validation phase — CSP over CAN on STM32F405 hardware.

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [Flight Software Architecture](docs/BAC-FSW-SDD-001.md) | BAC-FSW-SDD-001 | Node roles, operating modes, communication, FDIR |
| [Protocol Trade Study](docs/BAC-FSW-TN-001.md) | BAC-FSW-TN-001 | SpaceCAN vs CSP evaluation and recommendation |
| [PoC Test Procedure](docs/BAC-FSW-TP-001.md) | BAC-FSW-TP-001 | Hardware setup, build instructions, test procedures |
| [Code Quality Guide](docs/BAC-FSW-QA-001.md) | BAC-FSW-QA-001 | Coding standards (MISRA-C, CERT-C, JPL), static analysis, hooks |
| [Renode MCU Simulation](renode/README.md) | — | Platform, scripts, and Robot Framework tests for hardware-free simulation |

## Development Sequence

1. ~~Architecture definition~~ — complete (SDD-001 v0.3.0)
2. ~~Protocol decision~~ — Hybrid CSP + SpaceCAN services (TN-001 v0.2.1)
3. **Zephyr workspace + PoC validation** (current) — see TP-001
4. **Protocol implementation** — heartbeat, time sync, housekeeping, telecommand
5. **Application integration** — node-specific tasks, FDIR, mode management
6. **Simulation and testing** — Renode (MCU), vCAN, SIL, HIL, dev kit
