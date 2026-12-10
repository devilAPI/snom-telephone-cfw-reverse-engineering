# Drop-in replacements (git submodules)

These are separate repositories, consumed here as submodules:

| Submodule | Contents |
|---|---|
| [`snom-hal-libs`](https://github.com/devilAPI/snom-hal-libs) | ABI-compatible `libhalaudio.so` / `libamxr.so` over the 6.18 ALSA card |
| [`snom-kernel-drivers`](https://github.com/devilAPI/snom-kernel-drivers) | Linux 6.18 platform, DMA, APM audio and ESW netdev drivers (patches + source) |

Fetch them after cloning:

```sh
git submodule update --init --recursive
```

`tools/kernel/build-kernel.sh` uses `dropins/snom-kernel-drivers/tools/apply.sh`
when the submodule is present (it applies patches 0001–0003 and installs the
defconfigs), and falls back to `kernel/patches/` otherwise.

The libraries are installed over the stock `/lib/libhalaudio.so` and
`/lib/libamxr.so`; they use the APM ALSA PCM from the `snom-audio` driver
instead of the vendor `/dev/halaudio` and `/dev/amxr` char devices. The
stock `media_daemon` still opens `/dev/ept0` directly, so the telephony DSP
side is unchanged.

## Model coverage

| Model | Kernel 6.18 drivers | `libhalaudio` / `libamxr` |
|---|---|---|
| D375 | full (audio, ESW, NAND, keypad, LCD) | tested |
| D385 | same BCM11107 board; machine + DTB added | same stock ABI |
| D785 | audio and ESW; main panel still needs the ST7586S/SPI driver | stock libs are byte-identical to the D375 |
| D815 | not applicable: DSP Group DVF99, ARM926, Linux 3.4 | not used; its `media_daemon` links `libasound` directly |

Both repositories build and publish a `dev-N` GitHub release on every push
to `master`; `N` is one higher than the previous `dev-*` tag.
