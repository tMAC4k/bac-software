# BAC-SBC-SUM-001 — SBC Build, Flash and Bring-up Guide

Step-by-step guide to go from a clean checkout to the F Prime flight software
running on the Raspberry Pi Compute Module 5 (CM5), first from a USB stick and
then standalone from the eMMC.

All repository paths below are **relative to the `bac-software` checkout**.
The Yocto workspace lives **outside** the repo (it pulls in poky and the meta
layers, which are not vendored); it is referred to as `<yocto-workspace>` and is
expected to sit next to the `bac-software` checkout:

```
<parent>/
├── bac-software/          this repository
└── <yocto-workspace>/     poky + meta layers + build/   (not in the repo)
```

> The BAC reference setup uses a Linux x86_64 build host (Pop!_OS / Ubuntu 22.04
> base). Network/credential values shown (IPs, SSID, GDS host) are the BAC lab
> defaults and are pointed out where you would change them.

---

## 0. Prerequisites (build host)

- Linux x86_64 with ~60 GB free disk.
- Yocto (scarthgap) host packages: `gawk wget git diffstat unzip texinfo gcc build-essential chrpath socat cpio python3 python3-pip python3-pexpect xz-utils debianutils iputils-ping python3-git python3-jinja2 libegl1-mesa libsdl1.2-dev pylint xterm python3-subunit zstd liblz4-tool file locales`.
- For the F Prime cross-compile: Python 3.10+, `python3-venv`, `meson`/`ninja`, and the **ARM GNU toolchain for aarch64** (the BAC setup uses `gcc-arm-10.2-2020.11-x86_64-aarch64-none-linux-gnu` unpacked in `/opt/toolchains`).
- `bmap-tools` for flashing (`sudo apt install bmap-tools`).

---

## 1. Clone and fetch submodules

```bash
git clone <bac-software-url> bac-software
cd bac-software
git -C large-node/fprime submodule update --init --recursive    # NASA F Prime v4.1.1
```

---

## 2. Cross-compile the F Prime flight software for aarch64

The flight software (`BacSbc`) is cross-compiled **outside Yocto**, using F Prime's
built-in `aarch64-linux` toolchain plus the ARM GNU toolchain. (Doing it on the
x86 host avoids the FPP autocoder bug on 16 KB-page kernels — the CM5 kernel is
`-16k`.)

```bash
cd large-node/fprime
python3 -m venv fprime-venv
. fprime-venv/bin/activate
pip install -r lib/fprime/requirements.txt          # fprime-util, fpp, fprime-gds

export ARM_TOOLS_PATH=/opt/toolchains                # parent of the aarch64 toolchain
fprime-util generate aarch64-linux
fprime-util build   aarch64-linux
```

Result:
- Binary: `large-node/fprime/build-artifacts/aarch64-linux/BacSbc/bin/BacSbc` (ELF aarch64, glibc).
- Dictionary: `large-node/fprime/build-artifacts/aarch64-linux/BacSbc/dict/BacSbcTopologyDictionary.json` (used by the GDS).

### 2a. Cross-compile libcsp (real CAN in CspBridge)

`CspBridge` links a statically-built libcsp v2.2 so it can talk SocketCAN. Build
it once with the same ARM toolchain, installing into the path the CMake build
expects (`large-node/fprime/lib/libcsp-aarch64`):

```bash
# from the libcsp checkout (modules/lib/libcsp), with an ARM meson cross-file
# pointing at $ARM_TOOLS_PATH:
meson setup build-aarch64 --cross-file <arm-cross.ini> \
      --default-library=static -Dversion=2 \
      --prefix=<abs-path>/large-node/fprime/lib/libcsp-aarch64
ninja -C build-aarch64 install
```

> libcsp v2.2 has no meson `socketcan` option, so `can_socketcan.c` is compiled
> *inside* CspBridge with a no-op `libsocketcan` shim — `can0` is brought up by
> the OS (systemd-networkd), not by libcsp. See `large-node/fprime/BacSbc/Components/CspBridge/`.

Re-run `fprime-util build aarch64-linux` after libcsp is installed so the
aarch64 build links the real CAN path.

---

## 3. Build the Yocto image

The image is `core-image-minimal` for `MACHINE = bac-cm5-carrier`. The
`meta-bac` layer lives in this repo (`large-node/yocto/meta-bac`); the Yocto workspace
references it.

In `<yocto-workspace>` (poky + meta-openembedded + meta-raspberrypi already
present), initialise the build env and configure:

```bash
. poky/oe-init-build-env build
```

`conf/bblayers.conf` must include: `meta-openembedded/{meta-oe,meta-python,meta-networking,meta-multimedia}`, `meta-raspberrypi`, and `meta-bac` (point it at `<abs-path>/bac-software/large-node/yocto/meta-bac`).

`conf/local.conf` must set:

```
MACHINE = "bac-cm5-carrier"
INIT_MANAGER = "systemd"
INHERIT:remove = "create-spdx"
# WiFi firmware license is accepted by the machine conf (synaptics-killswitch)
```

> The `bac-fprime` recipe packages the **prebuilt** `BacSbc` from
> `large-node/fprime/build-artifacts/aarch64-linux/` (it expects the repo next to the
> Yocto workspace). Run step 2 before building.

Build:

```bash
deactivate 2>/dev/null        # leave the fprime venv if active
bitbake core-image-minimal
```

Image (compressed wic + bmap):

```
build/tmp/deploy/images/bac-cm5-carrier/core-image-minimal-bac-cm5-carrier.rootfs.wic.bz2
```

---

## 4. Flash to a USB stick (first boot)

The recommended bring-up path is: boot the CM5 from USB once, then copy the
image to the eMMC. Identify the USB device first (**double-check** it is the
stick, not a system disk):

```bash
lsblk -o NAME,SIZE,TYPE,VENDOR,MODEL
sudo wipefs -a /dev/sdX
sudo bmaptool copy core-image-minimal-bac-cm5-carrier.rootfs.wic.bz2 /dev/sdX
```

### 4a. USB-boot fixup (cmdline + fstab)

The wic targets the **eMMC** device names. To boot the same image from **USB**,
the boot partition and root must be referenced by `PARTUUID` (which follows the
partition regardless of `sdX` vs `mmcblk0`). Mount the boot partition (`sdX1`)
and edit `cmdline.txt`, and the rootfs (`sdX2`) `/etc/fstab`:

- `cmdline.txt`: change `root=/dev/mmcblk0p2` → `root=PARTUUID=<ptuuid>-02`.
- `/etc/fstab`: change the `/boot` line from `/dev/mmcblk0p1` →
  `PARTUUID=<ptuuid>-01 ... defaults,nofail`.

Get `<ptuuid>` (the disk identifier) with:

```bash
sudo blkid -s PTUUID -o value /dev/sdX
```

> On the **eMMC** these fixups are not needed — `mmcblk0p1`/`mmcblk0p2` are the
> real devices there. This step is only because we boot the eMMC-targeted image
> from USB.

---

## 5. Boot the CM5 from USB and validate

Insert the stick, power the CM5. The image has OpenSSH and an empty root
password (debug-tweaks). It comes up on WiFi (`wlan0`, see config in step 7).

```bash
# from the build host / LAN:
ssh root@<cm5-ip>                 # BAC default wlan0: 192.168.3.167
systemctl is-system-running       # expect: running
systemctl is-active bac-sbc       # expect: active (F Prime autostarts)
ip -br addr                       # wlan0 has the static IP
ip -d link show can0              # CAN interface (see "Known issues")
```

To see telemetry, run the GDS on the host (step 8) before/while the CM5 boots —
`bac-sbc` is an F Prime TcpClient that connects out to the GDS.

---

## 6. Deploy to the eMMC (standalone, no USB)

With the CM5 booted from USB, write the same image to the eMMC and then boot
without the stick. The eMMC is `/dev/mmcblk0`; the USB stick is `/dev/sd*`.

From the build host, stream the image to the CM5's eMMC over the network:

```bash
bzcat core-image-minimal-bac-cm5-carrier.rootfs.wic.bz2 \
  | ssh root@<cm5-ip> "dd of=/dev/mmcblk0 bs=1M; sync"
```

Then power off, **remove the USB stick**, and power on. The CM5 boots from the
eMMC: root on `/dev/mmcblk0p2`, no cmdline/fstab fixups required.

> First boot of a freshly written image: WiFi associates automatically because
> `wpa_supplicant@wlan0` is enabled at build time by `bac-net`.

---

## 7. Network and runtime configuration

| What | Where |
|------|-------|
| Static IPs (eth0 192.168.3.165, wlan0 192.168.3.167) | `large-node/yocto/meta-bac/recipes-bac/network/files/{10-eth0,20-wlan0}.network` |
| CAN bring-up (can0 @ 500 kbit/s) | `large-node/yocto/meta-bac/recipes-bac/network/files/30-can0.network` |
| WiFi SSID / passphrase | `large-node/yocto/meta-bac/recipes-bac/network/files/wpa_supplicant-wlan0.conf` |
| GDS host the FSW connects to | `large-node/yocto/meta-bac/recipes-bac/fprime/files/bac-sbc.service` (`-a <ip> -p 50000`) |
| CAN SPI overlay (MCP251863) | `large-node/yocto/meta-bac/conf/machine/bac-cm5-carrier.conf` (`RPI_EXTRA_CONFIG`) |

---

## 8. Ground Data System (GDS)

On the host (BAC default GDS host: `192.168.3.121`):

```bash
cd large-node/fprime
. fprime-venv/bin/activate
fprime-gds --dictionary build-artifacts/aarch64-linux/BacSbc/dict/BacSbcTopologyDictionary.json \
           --gui none -n
```

The CM5's `bac-sbc` connects to `<gds-host>:50000`; `comm.py.log` in the GDS
`logs/<timestamp>/` directory shows the FSW connecting and telemetry frames
arriving.

---

## Known issues / open items

- **CAN (`can0`)**: requires the MCP251863 SPI overlay to be applied correctly
  (`dtoverlay=mcp251xfd` on its own line in `config.txt`) and the hardware
  present. Tracked in the SBC issues.
- **Camera / sensors**: `CamCapture` (libcamera) and `HkCollector` (I2C
  BNO055/INA2xx) are still stubs.
- The CM5 has no RTC backup battery; the image ships `/etc/e2fsck.conf`
  (`broken_system_clock = 1`) so the past-dated clock does not fail the boot fsck.
