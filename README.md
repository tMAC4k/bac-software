# Build a CubeSat – Software

Software, firmware, and development tooling for the Build a CubeSat (bac) project.

This repository contains flight-segment software, inter-node communication architecture, and supporting utilities used during development.

Subscribe to the [YouTube channel](https://www.youtube.com/@buildacubesat) for regular updates and [join the Discord](https://discord.gg/yeusgM75ys) for current discussions in the `#flight-software` channel.


## Repository Structure

### [flight-segment/](flight-segment/)
* Primary flight software source code.
* Architecture and implementation for the CubeSat onboard systems.
* Includes OBC, MCU, and EPS software components.

### ground-segment/
* Reserved for future ground software components.
* This may include ground station tools, telemetry processing,
* command uplink utilities, and simulation infrastructure.
* (Directory not yet implemented.)

### [utilities/](utilities/)
* Development tools and helper scripts.
* These are not flight software. Examples include:
  * KiCad rendering/export helpers
  * Build scripts
  * Test or analysis utilities

### [CONTRIBUTING.md](CONTRIBUTING.md)
* Current contribution workflow and branch policy.


## Project Status

The flight software is currently in PoC validation phase.

- Communication protocol decided: **Hybrid CSP + SpaceCAN services** (see [TN-001](flight-segment/docs/BAC-FSW-TN-001.md)).
- CSP over CAN PoC in progress on STM32F405 hardware (see [TP-001](flight-segment/docs/BAC-FSW-TP-001.md)).
- No stable flight release yet.
- Interfaces and internal APIs are subject to change.

This repository should not be considered flight-ready.


## Documentation

| Document | Description |
|----------|-------------|
| [BAC-FSW-SDD-001](flight-segment/docs/BAC-FSW-SDD-001.md) | Flight Software Architecture |
| [BAC-FSW-TN-001](flight-segment/docs/BAC-FSW-TN-001.md) | Communication Protocol Trade Study |
| [BAC-FSW-TP-001](flight-segment/docs/BAC-FSW-TP-001.md) | CSP over CAN PoC Test Procedure |
| [BAC-FSW-QA-001](flight-segment/docs/BAC-FSW-QA-001.md) | Code Quality and Static Analysis Guide |


## Code Quality

All code is checked automatically via pre-commit hooks. The project enforces:

- **MISRA-C:2012** (Zephyr's 147-rule subset) via cppcheck
- **CERT-C** secure coding via clang-tidy
- **JPL Power of 10** design rules via compiler flags and code review
- **Zephyr coding style** (Linux kernel style) via clang-format

See [BAC-FSW-QA-001](flight-segment/docs/BAC-FSW-QA-001.md) for full details, tool versions, and installation instructions.

Quick setup:

```bash
pip install --user pre-commit
# cppcheck and clang-tidy/clang-format are native tools — install via:
#   Debian/Ubuntu: sudo apt install cppcheck clang-tidy clang-format
#   macOS:         brew install cppcheck llvm
./scripts/setup-hooks.sh
```


## Development Workflow

- The `main` branch represents the current working baseline.
- All changes are merged via Pull Requests.
- Direct pushes to `main` are disabled.

See [CONTRIBUTING.md](CONTRIBUTING.md) for full workflow details.


## Versioning

This project follows Semantic Versioning ([SemVer 2.0.0](https://semver.org/spec/v2.0.0.html)).

Until version 1.0.0:
- Breaking changes may occur between minor releases.
- Interfaces are not guaranteed to remain stable.

Stable releases will be tagged once a validated flight baseline exists.


## License

Source code in this repository is licensed under the [MIT License](LICENSE).

Note: Hardware, CAD, and documentation repositories are licensed separately.

## Disclaimer

This software is experimental and under active development.

It has not been flight-qualified, formally verified, or validated for
mission-critical or safety-critical applications.

Use in hardware testing, high-altitude balloon flights, suborbital and orbital missions,
or other real-world systems is done at the user's own risk.

The authors and contributors assume no liability for damages or failures
resulting from its use.

## Supporting This Project

The most impactful way to support this project is by contributing to the code.

If you’d like to support the _Build a CubeSat_ project financially, consider these options:

*   [Patreon](https://www.patreon.com/buildacubesat)
*   [KoFi](https://ko-fi.com/buildacubesat)
*   [PayPal](https://tinyurl.com/bac-donate)
