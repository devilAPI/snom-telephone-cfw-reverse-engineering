# Porting plan: replacing the 2.6.27 modules on 6.18

**Status (2026-12-10):** steps 1–3 now have in-tree implementations in
`kernel/patches/0002-ARM-snom-add-DMA-ESW-and-APM-audio.patch`:

- `arch/arm/mach-snom/dma.c` + `csp/dmacHw*` — the CSP DMA layer;
- `arch/arm/mach-snom/snom-esw.c` — the ESW netdev;
- `arch/arm/mach-snom/snom-audio.c` — the APM ALSA PCM.

They build in the 6.18.67 tree and pass the QEMU tests described below
(`tinyplay rc=0`, DHCP lease on the ESW netdev). Real-hardware validation is
the remaining step for these three. Steps 4–5 (stock-app compatibility and
the EPT) are still open.

This is ordered by dependency and by risk. Each step names the evidence it
relies on and what "done" means.

## 0. Legal shortcut (do this first, in parallel)

`halaudio_apm.ko`, `halaudio_i2s.ko`, `halaudio_pcm.ko`, `halaudio_usb*.ko`,
`ept_driver.ko`, `csx*.ko`, `gist.ko` and `sigmorph.ko` are **GPL v2**, and
`bcmring_net`/`bcmring_esw` are built into the GPL kernel. snom/Broadcom
must provide that source on request. A written request (or the snom GPL
download page for the exact 10.1.64.17 build) would replace most of the
guesswork below with exact C.

The proprietary remainder — `halaudio.ko`, `amxr.ko`, `bcmring_eth_sla.ko`,
`ept_core.ko`, `halCodecRdxServer.ko` — is what this repository must
re-implement. `amxr` and the `halaudio` framework are the tractable parts.

## 1. DMA engine (`dmacHw`)

The stock kernel uses the `dmacHw_*` CSP API for Ethernet TX/RX and for APM
audio. The same API is in Linux 3.0 under
`arch/arm/mach-bcmring/csp/dmac/` (GPL v2):

- `dmacHw.c` (917 lines) — controller/channel/descriptor programming;
- `dmacHw_extra.c` (1017 lines) — higher-level transfer helpers;
- `dmacHw_reg.h`, `dmacHw_priv.h` — register and descriptor layout.

Tasks:

1. Copy the four files into `arch/arm/mach-snom/csp/dmac/` (with the
   Broadcom copyright headers intact).
2. Replace the 3.0-era `MM_IO_BASE_DMA0` macros with `ioremap()` of
   `0x3000_0000` and a `struct bcmring_dma` passed down.
3. Adapt `request_irq`/`free_irq`, `dma_alloc_coherent`, and the removed
   `init_timer`/`del_timer` calls.
4. Add a small `dmaengine` wrapper *or* keep the native API and share it
   between the net and audio drivers. Keeping the native API is less work
   and matches the decompiled call sites (`dma_transfer(ch, 0x100000, ...)`).

**Done when:** a loopback transfer (memory→memory, then memory→I2S FIFO)
completes in QEMU with a modelled or mocked controller, or at least compiles
and the descriptor layout matches `dmacHw_reg.h`.

## 2. Ethernet: ESW netdev

Evidence: [esw.md](esw.md), plus the GPL `bcmring_net` driver.

Order:

1. **Register layer** — `bcmring_esw_regs.h` with the windows and bits from
   esw.md. Add the chip-ID unlock write (resolve the missing address first:
   decompile `ethHw_stg_stp_set` and follow the literal-pool relocation).
2. **PHY/MDIO** — implement `mii_read/write` using the MII command/data/op
   registers and a timeout. Register an `mdio_bus` so PHYs appear in
   `phylib`.
3. **Switch init** — clock/reset, `ethHw_Init` sequence, port enable, STP,
   VLAN defaults. At this point the switch forwards without the CPU.
4. **Netdev** — TX/RX rings on `dmacHw`, NAPI poll, MAC address from
   device-tree/ATAGS. The stock driver's structure is in esw.md; the
   descriptor format is in `dmacHw_reg.h`.
5. **Optional** — keep the `esw` char device (major 230) as a compatibility
   shim for the stock configuration tools, or move to switchdev.

**Verify without hardware:** build-only first. In QEMU there is no ESW model;
virtio-net remains the emulator NIC. A register-level unit test can check
that the init sequence matches the decompiled one.

## 3. Audio: ALSA SoC

Evidence: [audio-apm-i2s.md](audio-apm-i2s.md),
[audio-halaudio.md](audio-halaudio.md).

1. **I2S DAI** — `sound/soc/bcmring/snom-i2s.c`. PIO first:
   - `hw_params`: program word size/mode and the rate table divider.
   - `trigger`: enable/disable `CFG_RX`/`CFG_TX`.
   - playback/capture: a timer or FIFO interrupt every period, write/read
     16-bit samples through `base+0x08`. No DMA required for 16 kHz mono.
2. **APM codec** — `sound/soc/bcmring/snom-apm.c`:
   - `regmap` over the 0x3060_0000 block;
   - DAPM widgets for DAC/ADC, PGA, speaker amp, sidetone;
   - `set_bias_level` = the power state machine from halaudio;
   - `hw_params` = the sample-rate table above;
   - `set_fmt`/`set_tdm_slot` for the mono channel layout.
   The missing DMA FIFO address only matters for the DMA backend; PIO on
   I2S does not need it, and APM can be brought up later.
3. **Machine driver** — `snom-d375-audio.c`, links APM ↔ I2S, adds the
   "Speaker"/"Handset" DAPM routes, and exposes a normal
   `/dev/snd/pcmC0D0p`.
4. **Optional DMA** — replace PIO with `dmacHw` once step 1 is stable.

**Done when:** `aplay`/`tinyplay` plays a 16 kHz mono WAV to the APM DAC on
hardware. In QEMU, the existing virtio-snd card is the test backend.

## 4. Userspace compatibility (the stock app)

The stock `media_daemon` and `lcsD815` expect `/dev/halaudio`, `/dev/amxr`
and `/dev/ept0`. Replacing `/dev/ept0` means re-implementing the PhoneXChange
VRG protocol — a separate project. Two intermediate options:

1. **CUSE daemon** — implement the `halaudio`/`amxr` ioctl tables in
   userspace (`/dev/halaudio` via CUSE) backed by ALSA and the portable
   `amxr` in `src/audio/amxr/`. Works on 6.18 without a custom kernel
   driver; the stock app can keep using its ABI. `/dev/ept0` still needs the
   EPT work.
2. **Kernel shim** — a small `misc` driver with the same ioctls, calling the
   ALSA card. Lower latency, more kernel code.

For the CFW's own apps (Doom, NES, Navidrome, intercom) the simpler path is
to link `libsnomhal` (open ABI) directly and use ALSA; no compatibility layer
is needed.

## 5. Order of work and what can be tested where

| Step | Testable in QEMU | Needs hardware |
|---|---|---|
| dmacHw port | build + unit test only | yes |
| ESW registers/PHY | build only | yes |
| ESW netdev | build only | yes |
| I2S PIO | build; loopback with a mocked FIFO | yes |
| APM codec | build; regmap sequence test | yes |
| amxr library | **yes, fully** (unit tests) | no |
| halaudio ABI library | **yes** (mock backend) | no |

The last two are why the portable implementations exist: they can be tested
now, on the host, and they remove the proprietary `libamxr.so` /
`libhalaudio.so` from the userspace stack even before the kernel drivers are
ready.

## 6. Things not to repeat

- Do not try to load the 2.6.27 `.ko` files on 6.18; the module ABI, the
  `gos*` kernel services and the `dma_*` API are gone.
- Do not assume the stock `fmt=0` default; it is big-endian and byte-swaps
  every sample (see `docs/sound.md`).
- Do not hard-code the APM divider; use the table/Q31 formula above.
- The snom board swaps ESW ports 0 and 1 (`ETH_PORT_MASK_SNOM_SWAP`).
