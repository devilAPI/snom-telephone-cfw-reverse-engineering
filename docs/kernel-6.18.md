# Linux 6.18 LTS on the Snom D375

Status: **emulator bring-up working; hardware bring-up not started.** The D375
still runs Linux 2.6.27.47. This document is the plan for replacing that kernel
with a current 6.18.x longterm kernel, and records what already works in QEMU.

The 6.18 port lives in `kernel/` and `tools/kernel/`. It does not change the
stock firmware images or the 2.6.27 boot path. The phone is off, so everything
below was tested in the `snom-d375` QEMU machine only.

## Model coverage

The same tree now describes three BCM11107 phones. The platform patch is
`0001`, the DMA/APM/ESW patch is `0002`, and `0003` adds the D385 and D785
machines, their DTBs and generic `snom,bcm11107-*` compatibles.

| Model | Status |
|---|---|
| D375 | reference; APM audio and ESW verified in QEMU |
| D385 | same board design as the D375; machine entry and `snom-d385.dtb` |
| D785 | APM audio and ESW verified in QEMU; its main panel is an ST7586S over SPI and still needs its own driver |
| D815 | not applicable: DSP Group DVF99 (ARM926), Linux 3.4 and plain ALSA |

The stock `libhalaudio.so` / `libamxr.so` are byte-identical on the D375 and
D785, so the drop-in libraries from `dropins/snom-hal-libs` serve both. The
D815 never uses them; its `media_daemon` links `libasound` directly.

## Why 6.18 and what it changes

| | stock D375 | this plan |
|---|---|---|
| Kernel | Linux 2.6.27.47, ARMv6, legacy uImage | Linux 6.18.x longterm (currently 6.18.67) |
| Board description | `arch/arm/mach-bcmring`, board file, ATAGS | device tree, new `arch/arm/mach-snom` |
| Interrupts | three PL190 VICs | same, described as three root VICs |
| Timers | SP804 / BCM timers | mainline `timer-sp804` |
| Console | PL011 | mainline `amba-pl011` |
| Modules | 49 vendor `.ko` files, 2.6.27 ABI | in-tree drivers; vendor `.ko` files cannot load |
| Userland | glibc 2.19, ARM EABI5 soft-float | unchanged (the closed phone app needs it) |

The important consequence: **the existing glibc 2.19 userland still runs
unchanged** on 6.18. The binaries are ARM EABI5 and the syscall ABI has not
broken. What cannot survive is the kernel-module ABI: `halaudio.ko`,
`ept_core.ko`, `amxr.ko` and the other 2.6.27 modules must be replaced by
in-tree drivers or ported source.

## What already works (2026-12-09, QEMU)

Built with `tools/kernel/build-kernel.sh`, booted with
`tools/kernel/run-kernel.sh`:

- 6.18.67 compiles for ARMv6 soft-float and boots in under one second.
- `printk`, `earlycon`, `ttyAMA0`, `ttyAMA1`, SP804 clocksource/sched_clock,
  all three VICs, and the `arm1176jzf-s` CPU are detected.
- The **real CFW rootfs** (162 MB, unpacked from
  `firmware/custom/snomD375-10.1.64.17-SIP-r.bin`) boots as an initramfs or
  from a **virtio disk** (`/dev/vda`, ext4).
- **Virtio network works**: a virtio-net NIC gets DHCP 192.0.2.77, and `lid`
  runs its IPv4 monitor on `eth0`. This closes the emulator's biggest hardware
  gap without porting the proprietary ESW switch.
- **NAND/UMI works in the emulator**: `snom-nand` reads the K9F1G08, the
  `mtdparts` parser creates the eight partitions, JFFS2 mounts mtd7, and `rcS`
  starts from the real rootfs. This is the same storage path as the phone.
- **Generic emulator audio works**: a third virtio transport plus `snd-virtio`
  creates an ALSA card; `tinyplay` played a WAV into QEMU's `wav` backend.
  This is not the phone's `halaudio`/`amxr` DSP interface.
- The **4 MB boot path** is built: a 3.28 MB `zImage` + appended DTB in a
  uImage at the stock load address `0x0D000000`, booted from the emulated NAND
  with the real phone cmdline and MAC. A signed
  `firmware/custom/snomD375-6.18-test-SIP-r.bin` was produced and verified.
- bash 5.0.16, htop 3.5.3, nano 7.2, `unzip`, `bindmount`, `fbshot`,
  `keyinject`, Doom, InfoNES, Gambatte, gpSP, navplay, micstream and spkstream
  all start. Their only failures are the same hardware absences the 2.6.27
  emulator has (`/dev/halaudio`, `/dev/amxr`, a game ROM, a WAD).
- The **real `rcS` boot** brings up the phone app: the screen shows the
  Language wizard, and `keyinject` drives it through Language, Time Zone,
  Account and the welcome screen. `lcsD815` stays up. The CFW panel returns
  401/200, SSH works, the remote screen/keypad and scripts work, and the phone
  web UI accepts Digest `admin`/`snom375`.
- The app's first-run setup is not completed (no account/registrar), which is
  also true of a fresh stock emulator. `tests/remote.sh`'s SETTINGS check needs
  a configured idle screen, not a kernel change.
- Audio, calls, intercom, speaker and Navidrome playback **cannot be tested in
  QEMU**: the machine has no audio or voice-DSP model. The stock 2.6.27
  emulator has the same limitation.
- New in-tree drivers: `snom-lcd` (`/dev/fb0`, 480x272 BGRX, two virtual
  pages like the stock framebuffer), `snom-keypad` (`/dev/input/event0`, raw
  matrix codes the app expects) and `snomled` (`/dev/snomled`, LED command
  interface; writes are accepted until the real LED driver is ported).
  A QEMU screenshot of a test pattern proves the scanout path.
- The kernel is trimmed to **3.0 MiB compressed** (3,153,552 bytes with IPv6,
  or 2.84 MiB without). It fits the phone's 4 MB `kernel` partition.
- First executable update: htop 3.5.3 is built (`out/htop`) and verified on
  6.18. It is deliberately not swapped into the 2.6.27 image yet; the current
  image keeps htop 3.3.0 until the kernel switch is tested end to end.

### Closed-source modules: reverse engineering and replacements

The two hardware gaps left in the QEMU bring-up (ESW Ethernet, APM/amxr
audio) are exactly the parts whose 2.6.27 drivers are not in this repo. They
have now been reverse-engineered from the stock binaries, and the notes are
in [docs/re/](re/README.md):

- [docs/re/esw.md](re/esw.md): the switch windows, init, ports, MII,
  link/speed, VLAN and the packet path, plus the finding that the DMA engine
  is GPL source in Linux 3.0.
- [docs/re/audio-halaudio.md](re/audio-halaudio.md): the complete
  `/dev/halaudio` ioctl ABI (corrected sizes), the `fmt` quirk, power states
  and the framework object model.
- [docs/re/audio-amxr.md](re/audio-amxr.md): the `/dev/amxr` ABI, port and
  connection descriptor layout, the 14 resampler filters and the Q16 loss
  table.
- [docs/re/audio-apm-i2s.md](re/audio-apm-i2s.md): APM and I2S register maps,
  clocks, reset, per-channel enable, the sample-rate table and the DMA path.
- [docs/re/porting-plan.md](re/porting-plan.md): what to write, in which
  order.

The kernel symbol table of the stock image can be recovered reproducibly with
[`tools/re/`](../tools/re/README.md) (`tools/re/fw-symbolize.sh`), which makes
the built-in `bcmring_net`, `bcmring_esw`, `halaudio` and `amxr` drivers
readable by name in Ghidra/objdump.

The 6.18 tree now contains in-tree drivers built from that work
(`kernel/patches/0002-ARM-snom-add-DMA-ESW-and-APM-audio.patch`):

- `arch/arm/mach-snom/dma.c` + `csp/dmacHw*` — the Broadcom CSP DMA engine,
  ported from the GPL Linux 3.0 `mach-bcmring` code, with the 16 channel
  interrupts taken from device tree.
- `arch/arm/mach-snom/snom-audio.c` — APM codec ALSA PCM (playback and
  capture, 8–48 kHz, stereo playback downmixed to the mono codec).
- `arch/arm/mach-snom/snom-esw.c` — ESW netdev implementing the switch tag
  TX/RX protocol, port/MAC setup and the two ESW DMA channels.

Verified in QEMU: `tinyplay` plays a 48 kHz stereo WAV through the APM driver
(`rc=0`), and the ESW netdev obtains a DHCP lease (`192.0.2.77`) over the
QEMU ESW model. Hardware validation is still pending. The portable
`src/audio/amxr`, `src/audio/apm` and `src/net/esw` libraries remain as
host-tested references for the mixer and register sequences
(`tests/re.sh`).

The ABI-level drop-ins are separate repositories, added here as submodules:

- [`dropins/snom-hal-libs`](../dropins/snom-hal-libs/README.md) —
  `libhalaudio.so` and `libamxr.so` with the stock symbols/SONAMEs, backed by
  the ALSA card instead of `/dev/halaudio` and `/dev/amxr`. Install them over
  the stock libraries; `media_daemon` then uses ALSA without recompilation.
- [`dropins/snom-kernel-drivers`](../dropins/snom-kernel-drivers/README.md) —
  the DMA/APM/ESW driver patch and source.

`/dev/ept0` and the vendor switch-configuration char device (`/dev/esw`) are
still not replaced; calls/telephony and stock switch tools remain the gaps.

Reproduce the kernel boot:

```sh
tools/kernel/build-kernel.sh
tools/kernel/run-kernel.sh --initrd /path/to/initramfs.cpio.gz --headless
```

Host requirements: `docker`, `curl`, `xz`, `patch`, `python3` and `fdtput`
(`device-tree-compiler`). The build script downloads the 6.18.67 tarball once
into `.work/kernel-build` and builds the cross-toolchain image
`snom-kbuild` from `tools/kernel/Dockerfile` on first use. `KVER=6.18.x`
selects another stable release.

Reproduce the userspace result. The fast path boots the rootfs from a virtio
disk and gives it a virtio NIC:

```sh
tools/kernel/mkdisk.sh .work/fwrootfs .work/fwrootfs.ext4 384M
tools/kernel/run-kernel.sh --disk .work/fwrootfs.ext4 --net --headless
```

The initramfs path still works but needs 512 MB while it unpacks the 162 MB
rootfs:

```sh
tools/kernel/run-kernel.sh --rootfs .work/fwrootfs --mem 512M --headless
```

`tests/kernel/smoke.sh` builds a small rootfs and checks the console,
framebuffer and keypad markers automatically. `tests/kernel/userspace.sh
[ROOTFS]` boots the real CFW rootfs and checks bash, htop, nano, the
framebuffer, the keypad, the running `lcsD815` process and the absence of
crashes. Both pass on 6.18.67.

## Verification matrix (2026-12-09, QEMU)

The real `rcS` is booted from the ext4 disk with `--init /linuxrc`:

| Check | Result |
|---|---|
| 6.18 boot, console, VICs, timers, UARTs | pass |
| virtio-net DHCP + virtio-blk ext4 root | pass |
| NAND/UMI + `mtdparts` + JFFS2 on mtd7 | pass (QEMU, `NAND_ECC_NONE`) |
| generic emulator audio (`snd-virtio`, `tinyplay`) | pass (WAV written) |
| **APM codec ALSA** (`snom-apm`, `tinyplay` 48 kHz stereo) | **pass (rc 0)** |
| **ESW netdev** (`snom-esw`, switch-tag DMA, DHCP) | **pass (lease 192.0.2.77 in the QEMU ESW model)** |
| 3.28 MB phone uImage at `0x0D000000` + appended DTB, NAND root | pass in QEMU with the real cmdline/MAC |
| real NAND BCH/ECC and OOB layout | not ported |
| ESW Ethernet on real hardware | driver added; hardware validation pending |
| phone audio/DSP (`halaudio`/`amxr`, calls) | APM ALSA added; `halaudio`/`amxr` ABI and EPT still open |
| framebuffer, keypad, `/dev/snomled` | pass |
| `rcS` identifies the phone as `snomD375` | pass |
| phone app reaches and navigates the setup wizard (`keyinject`) | pass |
| CFW panel login (401/200), `tests/login.sh` | pass |
| SSH (port 22, password) | pass |
| phone web UI (Digest `admin`/`snom375`) | pass |
| remote screen/keypad, `tests/remote.sh` | all pass except the SETTINGS screen change, because the app is still in its setup wizard |
| scripts menu, `tests/scripts.sh` | pass |
| `tests/foundation.sh` | one menu entry mismatch in the source tree (`phone-games`), unrelated to the kernel |
| `tests/sysinfo.sh` | JSON works; the test assumes the phone's ~128 MB and 5 MTD partitions. The emulator has 256 MB and virtio, so those two assertions do not apply (the NAND/MTD driver is M2) |
| audio, calls, intercom, speaker, Navidrome playback | not testable: QEMU has no audio/DSP model |
| games | not run in this pass; they need ROMs/WADs and have no audio |

This is why the work is not pushed yet: the emulator-supported software
features work and the 4 MB image boots from NAND, but the real ESW Ethernet,
the NAND BCH/ECC engine and the closed audio/DSP stack are not ported. The
image would boot but the phone would have no network and no calls/audio.
The stock 2.6.27 emulator has the same audio limits.

Rootfs change for 6.18: `rootfs/d375/etc/fstab` no longer passes `defaults`
to sysfs/devpts. 6.18 rejects the option; the explicit `rw,nosuid,...` options
also work on 2.6.27.

## Architecture of the port

`kernel/patches/0001-ARM-add-Snom-D375-BCM11107-platform.patch` adds:

- `arch/arm/mach-snom/`: `ARCH_SNOM`, DT-only machine descriptors whose names
  are exactly `snomD375`, `snomD385` and `snomD785`. The stock `rcS` reads
  `/proc/cpuinfo` `Hardware` to select the phone type, so this string is part
  of the ABI.
- `arch/arm/boot/dts/snom/snom-d375.dts`: memory at `0x00200000`
  (`PHYS_OFFSET` 2 MB, like the stock kernel), three `arm,pl190-vic`
  controllers, one SP804 timer pair, two PL011 UARTs, the LCD and keypad.
  `snom-d385.dts` and `snom-d785.dts` are the same board description with
  their own model/compatible strings.
- `drivers/video/fbdev/snom-lcd.c`: the BCM CLCD scanout register at
  `0x30500000 + 0x10`, 480x272 BGRX, DMA buffer, mmap.
- `drivers/input/keyboard/snom-keypad.c`: the 5x18 active-low matrix at
  `0x8000d000`, INTC1 line 16, reports raw matrix positions as `EV_KEY` codes.
- `drivers/misc/snomled.c`: the `/dev/snomled` four-byte LED command
  interface. Writes are accepted and discarded until the real LED driver is
  ported.
- `drivers/mtd/nand/raw/snom_nand.c`: the UMI NAND command/address/data
  sequence, `mtdparts` and JFFS2. It currently uses `NAND_ECC_NONE`, matching
  the QEMU model; the real UMI BCH/ECC engine is still to be ported.
- `emu/board/snom_d375.c`: three emulator-only `virtio-mmio` transports at
  `0x30f00000`/`0x30f01000`/`0x30f02000` for the root disk, NIC and sound.
  They were moved out of `0x3060_0000` because the APM audio codec lives
  there on the real phone.
- build integration for `ARCH_SNOM`, the DTB, and `ARM_VIC_NR=4`.

The three VICs are all wired to the CPU IRQ through an OR gate. The mainline
VIC driver walks every registered controller on each IRQ, so they are described
as three root controllers; no custom OR-gate driver is needed.

The kernel is linked at the stock 2 MB physical offset and the emulator loads
the uncompressed `Image` at its `0x00208000` link address. `tools/kernel/mkuimage.py`
wraps it as a uImage. The emulator DTB (`*-512m.dtb`) only changes the memory
node so the full rootfs fits in RAM while it is tested; the phone DTB keeps the
254 MB map.

## Milestones

### M0. Plan and QEMU bring-up — done

- [x] Pick 6.18.x longterm (6.18.67 at the time of writing).
- [x] Add a DT platform and build it for ARMv6.
- [x] Boot to a console in `snom-d375`, with VICs, timers and UARTs.
- [x] Boot the real CFW rootfs and run the existing executables.
- [x] LCD framebuffer and keypad matrix.

### M1. Emulator device set — mostly done

- [x] `virtio-mmio` transports at `0x30f00000` and `0x30f01000`, plus
      `virtio-net-device` and `virtio-blk-device`. The rootfs now boots from a
      writable ext4 disk (`tools/kernel/mkdisk.sh`), and `eth0` gets DHCP.
- [x] `/dev/snomled` command device (writes accepted; the real LED driver is
      still to be ported).
- [x] Generic emulator audio: third virtio transport, `snd-virtio`, QEMU
      `wav` backend. Tested with `tinyplay` (rc 0, WAV written).
- [ ] `snom-rng` hwrng driver (optional: the kernel CRNG works without it, and
      nothing in the emulator test needs `/dev/hwrng`).
- [ ] Optional: an ESW Ethernet driver matching `emu/board/snom_d375.c` so the
      emulator exercises the same network path as the phone.
- [ ] Run the full `tests/kernel/` matrix against both the 2.6.27 and 6.18
      emulators and diff the pass/fail lists.
- [x] Reach the phone app's first-run wizard and drive it with `keyinject`
      (Language → Time Zone → Account → welcome). `lcsD815` stays up.
- [ ] Complete the app setup to the idle screen and run `tests/remote.sh`'s
      SETTINGS check. This is configuration, not a kernel gap; a fresh stock
      emulator stops at the same wizard.

### M2. Storage and the real boot path

The final image must boot from NAND, not from an initramfs.

- [x] UMI NAND command/address/data driver for the K9F1G08, `mtdparts`, and
      JFFS2 on `/dev/mtdblock7`. Verified in QEMU with the real rootfs.
- [ ] Port the UMI BCH/Hamming ECC engine and OOB layout. The emulator model
      has no ECC, so the driver uses `NAND_ECC_NONE`; the real phone's NAND
      needs the vendor ECC to read the existing rootfs reliably.
- [ ] Reproduce `rcS` on 6.18 without the 2.6.27 `insmod` calls.
- [x] **Fit the kernel in the 4 MB `kernel` partition.** The trimmed
      `snom_d375_defconfig` builds a 3,153,552-byte zImage (3.0 MiB) with IPv6,
      or 2,973,408 bytes (2.84 MiB) without it. The first working config was
      7.1 MB; BCM2835, USB, SCSI, MMC, sound, DRM, wireless, I2C/SPI, extra
      filesystems and debug options were removed. There is about 0.9 MiB of
      headroom for the uImage header and a small DTB.
- [ ] Decide how the DTB reaches the kernel: appended DTB
      (`CONFIG_ARM_APPENDED_DTB`) or a U-Boot environment change. Test the
      `AUTO_ZRELADDR`/`PHYS_OFFSET` interaction on the real load address.
- [x] Signed `.bin` build: the existing RSA/AES envelope and `boot/uImage`
      slot now carry the 3.28 MB phone uImage (zImage + appended DTB). The
      candidate is `firmware/custom/snomD375-6.18-test-SIP-r.bin` and it
      decrypts/verifies.

### M3. Phone hardware drivers

These are needed on the real D375, in rough order of importance:

- [ ] ESW Ethernet (`bcmring_eth_sla` replacement). The vendor driver is a
      2.6.27 binary and is not in mainline; the emulator uses virtio-net. A
      real-hardware driver needs the vendor register/protocol source or a
      reverse-engineering effort.
- [ ] Real NAND BCH/ECC and OOB layout (see M2); GPIO, backlight
      (`lcdfb-bl`), watchdog, RTC.
- [ ] USB host (OHCI/EHCI), SD/MMC, the 2D graphics engine, LEDs.
- [ ] Audio: `halaudio` plus the VPM/DSP modules. The current modules are
      2.6.27 binaries and cannot be loaded. There is no vendor source in this
      repository. The emulator's `snd-virtio` card is generic ALSA, not the
      `/dev/halaudio`/`/dev/amxr` DSP interface; the closed app and the CFW
      intercom/speaker/Navidrome still need that interface.
- [ ] `media_daemon`/LPCP path on real hardware; in QEMU it stays a stub.

### M4. Userspace: verify, then update

"Running as intended" means **the same observable behaviour as on 2.6.27 in
the emulator**, not that hardware-only features work without hardware. For each
binary: it starts, exits with the same class of result, and the kernel logs no
new oops or `ENOSYS` storm.

Order of work:

1. **Inventory and baseline** (done for the main set): record version, ABI,
   dynamic dependencies and expected result on 2.6.27.
2. **Keep the closed app on glibc 2.19.** `lcsD815`, `lid`, `media_daemon` and
   their libraries cannot be rebuilt. Do not remove `libc-2.19.so`,
   `libssl.so.1.1` or `libcrypto.so.1.1`; the app links them.
3. **Update the CFW tools first** (static musl, no ABI risk): htop, nano,
   `unzip`, `navplay`, `micstream`, `spkstream`, Doom, InfoNES, Gambatte,
   gpSP, `fbshot`, `keyinject`, `bindmount`, tinyalsa tools. They are already
   built by `tools/build/*.sh`; refresh the pinned versions and rebuild against
   the same musl armv6 toolchain.
4. **Replace the core utilities cautiously.** A current static busybox can
   replace the glibc busybox applets one group at a time, keeping a fallback in
   the image. Start with the applets `rcS` and the CFW scripts use, not all of
   them. bash 5.0.16 can stay until the busybox shell is proven.
5. **Crypto/SSH**: the CFW already ships OpenSSH 10.2p1 and OpenSSL 1.1.1w.
   Keep 1.1.1 for the app; link new tools statically against a current OpenSSL.
6. **Re-run the matrix** after each wave. Only then enable the new kernel in a
   signed image.

Inventory (current image):

| Binary | Version / notes | ABI | Plan |
|---|---|---|---|
| `snom/lcsD815` | 10.1.226.16, closed | glibc 2.19 dyn | keep |
| `snom/lid` | closed | glibc 2.19 dyn | keep |
| `snom/media_daemon` | closed, DSP | glibc 2.19 dyn | keep until audio driver exists |
| `bin/busybox` | stock, glibc 2.19 | dyn | replace with static musl, applet by applet |
| `bin/bash` | 5.0.16 | glibc 2.19 dyn | keep for now |
| `usr/bin/htop` | 3.3.0 in the image; 3.5.3 built and verified on 6.18 | static musl | replace and retest |
| `usr/bin/nano` | 7.2 | static musl | rebuild on update |
| `snom/cfw/bin/*` | bindmount, fbshot, keyinject, unzip | static musl | rebuild on update |
| `snom/cfw/*` games | Doom, InfoNES, Gambatte, gpSP | static musl | rebuild on update |
| `snom/cfw/navidrome/navplay` | static musl | static musl | rebuild on update |
| `snom/cfw/intercom/*` | micstream, spkstream | static musl | rebuild on update |
| OpenSSH/OpenSSL | 10.2p1 / 1.1.1w | static/dyn mix | keep 1.1.1 for the app |

## Risks and open decisions

- **4 MB kernel partition.** The lean kernel fits at 3.0 MiB, but the margin is
  thin. Every new built-in driver must be measured; optional ones should be
  modules on the rootfs. Repartitioning NAND remains a dangerous last resort.
- **Audio.** The DSP is not documented and the current driver is a 2.6.27
  binary. Without source, the new kernel cannot provide calls/audio.
- **Closed app.** It is the reason glibc 2.19 and OpenSSL 1.1.1 must stay. Any
  userspace update must not disturb `/lib`.
- **NAND/ECC.** A wrong ECC or partition mapping can brick the phone. Test
  against a dump and keep the recovery path.
- **DTB delivery.** U-Boot may not pass a DTB. Appended DTB is the least
  invasive path, but must be proven together with the load address.
- **Memory.** 256 MB total, 2 MB PHYS_OFFSET. The lean config has no CMA; the
  LCD allocates its 1 MiB buffer through `dma_alloc_wc`. The kernel and rootfs
  still leave little room, so keep optional drivers as modules.
- **Emulator shortcuts.** The 512 MB DTB and virtio disk/NIC are emulator-only
  conveniences. The phone must use the 254 MB DTB and the real UMI/ESW devices.

## File map

```
emu/board/snom_d375.c                             virtio transports (emulator only)
kernel/patches/0001-ARM-add-Snom-D375-BCM11107-platform.patch
kernel/configs/snom_d375_defconfig
kernel/arch/arm/boot/dts/snom/snom-d375.dts      (copy of the patched DTS)
tools/kernel/Dockerfile
tools/kernel/build-kernel.sh                     fetch, patch, build, uImage
tools/kernel/mkuimage.py
tools/kernel/mkinitramfs.sh
tools/kernel/mkdisk.sh                           build an ext4 rootfs image
tools/kernel/run-kernel.sh                       boot --initrd/--rootfs/--disk/--net
tests/kernel/smoke.sh                            console, fb, keypad
tests/kernel/userspace.sh                        real CFW rootfs compatibility
out/kernel/<version>/                            build output (not tracked)
.work/                                           build trees (gitignored)
```
