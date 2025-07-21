# HAB Test Flight Software

This repository contains the flight software used during the **first High Altitude Balloon (HAB) Test Flight of SN1** for the *Build a CubeSat* project.

## About

This code controls various aspects of the RP2040s and the CM5 HAB payload.

Check out these videos to learn more about the flight profile and test goals:

- [CubeSat Test Flight Prep: Part 1, Basics](https://youtu.be/qU6Iagl1-wc)
- [CubeSat Test Flight Prep: Part 2, Hardware and CONOPS](https://youtu.be/oYt2Qgd6jUw)

### Data collection:  
    - IMU and INA260 were part of the code but **did not function during this flight**  
### Telemetry:  
    - LoRa and LTE telemetry **worked during ground tests** but **failed in-flight** (issue still under investigation)  
### Logging:  
    - Logging to the **RP2040 internal storage** and to the **CM5 carrier board** **worked**  
    - Logging to **FRAM** was implemented but **did not work**  
### System mode management:  
    - Activity management (e.g., image capture rates, telemetry intervals) are implemented **only for the CM5**

## Disclaimer

This software is **experimental and not production-ready**.  
I'm not a professional software developer—this code is a learning project and much of it is **quickly prototyped**. Some features are incomplete or broken, and **I cannot guarantee correct or safe operation**.

Use at your own risk.

## License

Unless otherwise specified in individual files, this project is licensed under **CC BY-SA 4.0**.

Any third-party code or libraries included here retain their **own licenses**.

## Status

- **Tested:** First HAB test flight completed  
- **Known issues:**  
    - IMU and INA260 data not recorded  
    - LoRa failed in-flight (ground-tested OK)  
    - AFRAM logging failed  
- **Working features:**  
    - CM5 and RP2040 internal logging  
    - Flight phase management on CM5
