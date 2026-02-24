# Flight Segment

Zephyr-based flight software for the Build a CubeSat project.

## Status

Architecture definition phase. No flight software code yet.

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [Flight Software Architecture](docs/architecture.md) | BAC-FSW-ARCH-001 | Node roles, operating modes, communication, FDIR |
| [Protocol Trade Study](docs/protocol-trade-study.md) | BAC-FSW-TRADE-001 | SpaceCAN vs CSP evaluation and recommendation |

## Development Sequence

1. **Architecture definition** (current) — node roles, state machines, protocol analysis
2. **Protocol decision** — community review and selection
3. **Zephyr workspace setup** — west manifest, board definitions, CAN validation
4. **Protocol implementation** — heartbeat, time sync, housekeeping, telecommand
5. **Application integration** — node-specific tasks, FDIR, mode management
6. **Simulation and testing** — vCAN, SIL, HIL, flatsat
