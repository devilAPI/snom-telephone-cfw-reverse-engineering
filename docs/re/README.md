# Reverse-engineering notes: the closed D375 kernel modules

This directory holds what was learned by disassembling the proprietary
Broadcom/snom kernel modules and the 2.6.27 kernel image of the D375
(BCM11107 / "BCMring"). It exists so the 6.18 port can replace the 2.6.27
modules with in-tree, open drivers instead of guessing.

**Drop-in ABI replacements:** `dropins/snom-hal-libs` provides
`libhalaudio.so`/`libamxr.so` with the stock symbols and SONAMEs over ALSA;
`dropins/snom-kernel-drivers` holds the DMA/APM/ESW driver patch. Both are git
submodules of the firmware repository.

**Implementation status (2026-12-10):** the 6.18 tree now has in-tree
drivers built from these notes — `arch/arm/mach-snom/dma.c` plus
`csp/dmacHw*`, `snom-esw.c` and `snom-audio.c` (patch `0002`). Patch `0003`
adds the D385 and D785 machines and the generic `snom,bcm11107-*`
compatibles. In QEMU, the D375, D385 and D785 device trees boot; `tinyplay`
plays through the APM codec (`rc=0`) and the ESW netdev obtains a DHCP lease.
Real-hardware validation is the remaining step. See
[porting-plan.md](porting-plan.md).

Start here, then read:

| File | Subject |
|---|---|
| [esw.md](esw.md) | Ethernet switch (ESW), the `bcmring_net` driver and the 3 ports |
| [audio-halaudio.md](audio-halaudio.md) | `halaudio.ko` framework, `/dev/halaudio` ABI, power states |
| [audio-amxr.md](audio-amxr.md) | `amxr.ko` mixer/router, `/dev/amxr` ABI, connection descriptors |
| [audio-apm-i2s.md](audio-apm-i2s.md) | APM codec + I2S + PCM hardware register maps |
| [symbols.md](symbols.md) | Full function inventory of the eight key modules + kernel addresses |
| [porting-plan.md](porting-plan.md) | What to write for 6.18, in which order |

The reusable tooling that produced these notes is in
[`tools/re/`](../../tools/re/README.md). Everything in this directory is
derived from binaries that are already on the phone; no vendor source was
used except the GPL-2.0 `arch/arm/mach-bcmring` code from Linux 3.0 (cited
where used).

## Evidence and confidence

Three kinds of statements appear in these documents and are marked as such:

- **Observed** — read directly from a binary: a symbol, a register offset, a
  constant, a string, an ioctl number, a struct size. High confidence.
- **Inferred** — a name or meaning assigned from context (a register that is
  written with a value that also appears in a table, a bit that behaves like
  an enable). Medium confidence; the inference is spelled out.
- **Unknown** — not recovered. Listed explicitly so nobody mistakes silence
  for completeness.

The decompiled C in these notes is Ghidra output with the function and
variable names recovered from the symbol table. Register names such as
`APM_CH0_CTRL` are our names, not Broadcom's.

## How the symbols were recovered

The stock modules are **not stripped** (`nm` shows every function, including
`static` ones), which makes the module side almost trivial. The kernel image
is a self-decompressing `zImage`; the decompressed `Image` keeps
`CONFIG_KALLSYMS`, so the full 24,037-symbol table can be recovered:

```
tools/re/fw-symbolize.sh firmware/stock/snomD375-10.1.64.17-SIP-r.bin /tmp/re
# -> /tmp/re/Image, /tmp/re/vmlinux.elf (with .symtab)
```

The resulting `vmlinux.elf` is what `llvm-objdump` and Ghidra were pointed at.
Kernel addresses in these notes are link addresses (`0xc0008000` base).

## License findings (important)

The module licences are not uniform:

| Module | `.modinfo` licence |
|---|---|
| `bcmring_eth_sla.ko` | Proprietary |
| `halaudio.ko` | Proprietary |
| `amxr.ko` | Proprietary |
| `halCodecRdxServer.ko`, `af_rdx.ko`, `af_server.ko` | Proprietary (one says "Propreitary") |
| `ept_core.ko`, `ept_driver.ko`, `csx*.ko`, `pxc*.ko` | Proprietary |
| **`halaudio_apm.ko`, `halaudio_i2s.ko`, `halaudio_pcm.ko`** | **GPL v2** |
| `halaudio_usb.ko`, `halaudio_usbcore.ko` | GPL |
| `bcmring_net` / `bcmring_esw` (built into the kernel) | GPL v2 |

Two consequences:

1. The **hardware-facing audio drivers are GPL v2**, and so is the Ethernet
   driver. snom/Broadcom are obliged to provide that source on request. The
   register maps below are a fallback, not the only route.
2. The remaining proprietary parts are the *framework* (`halaudio.ko`), the
   *software mixer* (`amxr.ko`) and the *telephony middleware*
   (`ept_*`, `csx_*`, `pxc*`). Those are the parts an open replacement has to
   re-implement.

## The stack in one picture

```
 userspace                kernel 2.6.27                         hardware
 ---------                -------------                         --------
 media_daemon  ----> /dev/ept0   (ept_core + ept_driver) ----> EPT DSP
      |                   |
      |              /dev/amxr    (amxr.ko: soft mixer/router)
      |                   |
      +------------> /dev/halaudio (built-in char dev + halaudio.ko)
                          |
              +-----------+-----------+
              |           |           |
        halaudio_apm  halaudio_i2s  halaudio_pcm
              |           |           |
          APM codec    I2S0/I2S1    PCM/TDM
          (0x30600000) (0x80010000) (0x80011000)

 network: bcmring_net.ko (built-in) -> ESW windows 0x30400000/0x30480000/
         0x30490000/0x304a0000 -> 2 PHYs + CPU port, SoC DMA for packets
```

`amxr` is entirely software: ports are fed by the interface drivers' DMA
completion callbacks, and `amxr` mixes/resamples them in the ARM core. The
EPT is the only real "DSP" in the audio path, and it is not in this
repository's scope.

## What is *not* covered yet

- `ept_core.ko` / `ept_driver.ko` (PhoneXChange VRG stack) and `csx_*`.
  These are the call-control/telephony DSP side. `media_daemon` is stripped
  and 1.9 MB; this is a much larger reverse-engineering job.
- The NAND/UMI ECC engine (separate work; see `docs/kernel-6.18.md`).
- The LCD timing/backlight registers (the 6.18 driver only does UPBASE).
- The exact APM analog gain tables (coefficient tables were located, not
  fully decoded).
