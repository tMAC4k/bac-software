# Build a CubeSat – Software

Software, firmware, and development tooling for the Build a CubeSat (bac) project.

This repository contains flight-segment software, inter-node communication architecture, and supporting utilities used during development.

Subscribe to the [YouTube channel](https://www.youtube.com/@buildacubesat) for regular updates and [join the Discord](https://discord.gg/yeusgM75ys) for current discussions in the `#flight-software` and `#ground-segment` channels.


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

The flight software is currently in architecture and early implementation phases.

- Communication protocol selection in progress (SpaceCAN vs CSP-based hybrid).
- No stable flight release yet.
- Interfaces and internal APIs are subject to change.

This repository should not be considered flight-ready.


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

