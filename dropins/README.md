# Drop-in replacements (git submodules)

These are separate repositories, consumed here as submodules:

| Submodule | Contents |
|---|---|
| [`snom-hal-libs`](https://github.com/devilAPI/snom-hal-libs) | ABI-compatible `libhalaudio.so` / `libamxr.so` over the 6.18 ALSA card |
| [`snom-kernel-drivers`](https://github.com/devilAPI/snom-kernel-drivers) | Linux 6.18 DMA, APM audio and ESW netdev drivers (patch + source) |

Fetch them after cloning:

```sh
git submodule update --init --recursive
```

`tools/kernel/build-kernel.sh` uses the driver patch from
`dropins/snom-kernel-drivers/patches/` when the submodule is present, and
falls back to `kernel/patches/` otherwise.

The libraries are installed over the stock `/lib/libhalaudio.so` and
`/lib/libamxr.so`; they use `/dev/snd/pcmC0D0p` from the `snom-audio` driver
instead of the vendor `/dev/halaudio` and `/dev/amxr` char devices. The
stock `media_daemon` still opens `/dev/ept0` directly, so the telephony DSP
side is unchanged.
