# TRN Black Pearl firmware

[Open Pearl Control](https://cheesyserg.github.io/blackpearlRE/) · [Download DSP v8](https://github.com/cheesyserg/blackpearlRE/releases/tag/v8) · [Firmware internals](firmware/target/README.md)

Unofficial firmware and a WebHID controller for the TRN Black Pearl USB DAC with two CS43131 converters. The firmware is based on Black Pearl 0.5 and runs the audio processing on the dongle. Once settings are saved, the browser can be closed.

**Hardware compatibility** — This build targets the Black Pearl 0.5 hardware studied here. A matching USB ID alone does not establish compatibility. Keep a working recovery method and a copy of your original firmware before flashing. A full reflash can erase saved settings.

## Using Pearl Control

Open [Pearl Control](https://cheesyserg.github.io/blackpearlRE/) in desktop Chrome or Edge. **Try demo** runs with simulated data. The control panel also works offline from the ZIP on the [releases page](https://github.com/cheesyserg/blackpearlRE/releases).

1. Pause playback, lower the system volume and close other DAC utilities.
2. Select **Connect DAC** and choose the Black Pearl interface. The panel reads the current values from the device.
3. Adjust playback level, channel trim, PCM filter, LED or DSP settings. Select **Apply changes** and keep the DAC connected until verification finishes.
4. After changing playback modes, select the new output in Windows and check its volume before putting on headphones. Reconnect in Pearl Control to read the new mode.

The controller communicates directly with the DAC. VDC conversion runs in the browser. The page has no analytics, remote scripts or upload service. It cannot install firmware.

![Pearl Control in demo mode showing playback level, channel trim and filter selection](controller/preview.png)

## Playback modes

| USB product | Bypass effects | Extended | UAC2 PCM ceiling | Active PEQ bands |
| --- | --- | --- | ---: | ---: |
| Black Pearl DSP | Off | Off | 96 kHz | 6 |
| Black Pearl Standard | On | Off | 192 kHz | 10 |
| Black Pearl Extended | On | On | 384 kHz | 5 |

**DSP** supports Natural Bass, Subwoofer, AnalogX, tube simulation, headphone crossfeed and differential surround. **Pure bypass** skips software processing while retaining the selected USB identity, playback limits, DAC volume and DRE selection. UAC1 playback is limited to 96 kHz.

DSP and Standard share a ten-band preset. DSP runs the first six active bands in file order. Extended has a separate five-band preset and starts flat. When importing a longer profile in Extended mode, choose the bands to keep. The controller accepts matching 44.1 and 48 kHz VDC banks with peaking filters. See [filter conversion, flash layout and HID protocol](firmware/target/VIPER.md).

DRE is experimental. The firmware checks both chips on PCM startup. A successful readback confirms the register values only. To remove a saved override, select **Stock** and apply.

### Windows output selection

Earlier builds could leave Windows set to 384 kHz after the DAC switched to a 96 kHz limit. DSP v8 assigns each mode a distinct USB serial suffix so Windows can store separate formats. Only one mode is connected at a time. Windows may ask for permission again or select a different output.

If playback is silent, select the current Black Pearl output in Windows Sound settings, set the format to 48 or 96 kHz and reopen the player. The advertised rates are firmware limits. Sustained playback under full DSP load and Windows format retention need testing on each hardware and driver combination.

## Build from source

The standalone build uses GNU Make, Python 3, GNU binutils and a RISC-V bare-metal GCC toolchain. The release was built with GCC 14.2 under WSL. No factory image is needed.

```sh
make -C firmware standalone
sha256sum firmware/target/black-pearl-hybrid.bin
```

The output is a 262,144-byte image. Only the sealed BIN is intended for the updater. The linker emits an RWX segment warning because the original layout places writable state and code in the same instruction SRAM.

| DSP v8 | SHA-256 |
| --- | --- |
| `Black-Pearl-0.5-DSP-v8.bin` | `6af6da0bb769b6c07ef15099ea20e2f38d0f7b70bb9603c8b2327478fa0972c1` |

## Tests

Run from the repository root. The host models need a C compiler with UBSan. The DSP and HID tests also need Node.js and Python with Unicorn 2.1.4.

```sh
make -C firmware check
make -C firmware test-dsp
bash tests/compare-viper.sh
```

The last command uses GCC and G++ to compare the embedded effects with the pinned upstream implementation. For the browser smoke test, run `node tests/test.js` and open the generated `tests/smoke.html` in Chrome or Edge. The tab title reports the result.

For optional differential tests, supply your own unmodified Black Pearl 0.5 image as `firmware/stock.bin` and run `make -C firmware test-reference`. The verifier checks its digest before running comparisons. The factory image, its disassembly and vendor updater are excluded.

## Source and attribution

- [Firmware](firmware/target/) contains the RV32 application, startup and interrupt assembly, drivers, DSP, linker script and verification tools. [Image inventory](firmware/target/COVERAGE.md) maps the original layout.
- [Pearl Control](docs/index.html) is the same self-contained page served by GitHub Pages. [Controller files](controller/) include the Windows launcher and a flat test profile.
- [ViPERFX_RE](https://github.com/AndroidAudioMods/ViPERFX_RE/tree/eb65772bb01ef9040f8be034bd9315460f31394c/src/viper) provided the reference algorithms for the embedded effects. See [third-party notices](NOTICE.md).

This is an independent project. TRN and Cirrus Logic do not maintain this repository.
