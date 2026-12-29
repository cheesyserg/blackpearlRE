# TRN Black Pearl firmware

[Open Pearl Control](https://cheesyserg.github.io/blackpearlRE/) · [Download v18](https://github.com/cheesyserg/blackpearlRE/releases/tag/v18) · [Firmware internals](firmware/target/README.md)

Unofficial firmware and a WebHID controller for the TRN Black Pearl USB DAC with two CS43131 converters. The firmware is based on Black Pearl 0.5 and runs the audio processing on the dongle. Once settings are saved, the browser can be closed.

**Hardware compatibility** — This build targets the Black Pearl 0.5 hardware studied here. A matching USB ID alone does not establish compatibility. Keep a working recovery method and a copy of your original firmware before flashing. A full reflash can erase saved settings.

## Device controls

The [local controller](docs/index.html) and [v19 firmware](docs/firmware/Black-Pearl-0.5-v19-preview.bin) support live PCM filter and amplifier previews on both DACs. This is a development build tested in simulation only. Use **Open BIN** for this local build. The online updater follows the latest published release.

Pause playback and unplug headphones before changing topology. Under **Device**, selecting a filter or topology updates RAM and can briefly restart playback. **Apply changes** saves the choice. **Discard** restores the previous setting. These controls stay separate from DSP preset slots. Older firmware requires **Apply changes** to switch.

The current v19 preview uses normal idle power behavior. It ignores the standby setting from earlier previews. When PCM playback restarts, a short silent lead-in gives the output time to settle while the first audio samples stay buffered. The effects fades are unchanged. The startup queue is finite, and timing and analog output still need testing on real hardware.

The latest v19 preview also applies **Status LED**, **DRE**, **Pure bypass** and the **Independent volume** slider in RAM. Enable Independent volume and apply the mode first. Lower the level before switching bypass or DRE. DRE may briefly restart PCM and waits for PCM playback if the DAC is idle. **Apply changes** saves the choices and **Discard** restores the prior values. Earlier builds keep their original controls.

If a reply goes missing during connection, a settings read, a DSP profile transfer or save verification, Pearl Control retries the read up to twice. It never repeats a write or flash commit to recover a missing reply. Firmware updates use a separate protocol.

During a drag, Pearl Control combines repeated preview changes. In Independent mode, it spaces volume writes at least 70 ms apart and verifies the final position when movement stops. A missed reply triggers one more read without repeating the write. Connection, refresh and Apply also retry missing volume reads, up to three attempts total. Linked mode skips the independent slider read. If verification fails, the controller keeps the session open and blocks settings changes until a successful refresh. Check the level before listening. **Read settings** discards pending edits and restores the prior level. PEQ faders update the browser graph locally and send no HID reports while moving.

Pearl Control retries a missing preset block up to twice without repeating any writes. If all three reads time out, the message identifies the slot and block. The preset bank stays unavailable until **Read settings** succeeds. Other controls remain available. If this happened during a save, check the slot before saving again because the DAC may already have stored it.

| PCM filter | Response |
| --- | --- |
| 1 · FAST-LL | Fast, low latency |
| 2 · FAST-PC | Fast, phase compensated |
| 3 · SLOW-LL | Slow, low latency |
| 4 · SLOW-PC | Slow, phase compensated |
| 5 · NON OS | Non-oversampling emulation |

**Class AB** uses fixed supply rails (0x06). **Class H** adjusts the rails with the signal (0x1E). These are the two choices previously shown under Output register profile. See the [CS43131 datasheet](https://atta.szlcsc.com/upload/public/pdf/source/20241016/41C76C04C46C2737514F6D57BD7B1DC5.pdf#page=33), sections 4.3.1, 7.5.2 and 7.5.10. Register selection has been tested in simulation only.

## v18 DSP presets

Open [Pearl Control v18](https://cheesyserg.github.io/blackpearlRE/?v=18) in Edge or Chrome. **Try demo** uses temporary slots. Device storage requires [the v18 BIN](docs/firmware/Black-Pearl-0.5-v18-presets.bin). The firmware and controller have been tested in simulation only.

Choose one of 32 slots on the DSP page. Enter up to 16 characters, pause
playback and click Save to slot. This stores the PEQ editor, headroom,
effects, bypass switches and playback mode. Edited bands enable PEQ on
recall. Saving leaves playback unchanged. Volume and DRE stay independent.

Unplug headphones before Recall. If the mode changes, reconnect, check
volume and confirm the recall prompt. Pearl Control checks that the mode
and slot still match before continuing. Recall replaces the working PEQ
and DSP settings. The named slot stays intact until you save over it.

The PEQ editor shows six bands with effects, ten in Standard and five in
Extended. Turn off Pure bypass before editing. When switching to or from
Extended, you can edit a separate draft and use Save to slot immediately.
A new draft starts flat with 6 dB headroom. Switching back restores your
edits. Apply and reconnect to access the selected mode's working PEQ.
Use Revert EQ to load that profile in place of an edited draft.

Edit the name and choose Rename, or use Copy to duplicate a slot.
Export saves a slot to JSON. Import writes a validated JSON preset to
the selected slot. Normal updates and Clean install keep all 32 slots.
Export important presets before a full reflash. Hardware storage still
needs testing.

### Live DSP preview

Live DSP preview works with v18 and later. Start at low volume. Bass, AnalogX,
Tube, crossfeed, surround and DSP attenuation update in RAM as you edit. Effects can briefly restart. Choose Apply changes to save startup
settings or Discard to restore the previous values. Read settings and
Disconnect also undo previews. If you force-close the page, the preview
may remain audible until the DAC loses power.

PEQ, headroom, linked volume, routing and USB mode still use explicit controls.
Save to slot stores a named snapshot separately from startup settings.

## Updating firmware

[Download the latest release](https://github.com/cheesyserg/blackpearlRE/releases/latest) or open the **Firmware** tab in [Pearl Control](https://cheesyserg.github.io/blackpearlRE/). **The browser flasher is experimental and has only completed simulated transfers.** Keep a known-good BIN and the vendor Windows updater available.

1. Pause playback, disconnect headphones, connect one Black Pearl directly to USB and close any other updater or control apps. Use desktop Chrome or Edge.
2. Select **Get latest release** or **Open BIN**. Online downloads are compared against the GitHub Release SHA-256 digest. For local files, check the displayed digest against a trusted copy.
3. Select **Enter update mode** and choose the Black Pearl. Wait for it to reappear as **USB20**. If already in update mode, skip the restart.
4. Select **Connect USB20**. The app checks the HID reports, handshake, existing CPU layout, board identifier and EXT data before enabling installation. On units with the alternate factory record, the controller reads the full installed CPU and requires its SHA-256 to match a known Black Pearl build. The selected BIN alone cannot identify the device. You can exit without writing if the installed checksum matches.
5. Check the target and backup, then select **Install firmware** and confirm. Leave the page open, the computer awake and USB connected. A successful installation reads back the entire CPU region before requesting a reboot. Select **Connect DAC** when playback returns.

A normal installation writes only the CPU region. The updater requires matching EXT data and leaves settings sectors outside the write range. Back up your preferences first. If a write fails, keep the device connected and use the original updater with a known-good image. A partially written image may prevent the button shortcut from working.

## Clean install

Leave **Clean install** unchecked to keep saved settings. To start fresh, export both working PEQ profiles before entering update mode. Select **Clean install** in the Firmware tab, check the backup and headphones box and confirm the erase warning. You can reinstall the same version this way. Keep headphones unplugged until you check the volume after reboot.

Clean install requires recognized installed and target CPU images and a matching Black Pearl 0.5 EXT record. After the new CPU passes full readback, the controller clears the stock EQ, volume and board records, both working PEQ profiles and both copies of the DSP settings. It preserves other bytes, skips blank records and verifies the settings before reboot. An interruption can leave settings partially cleared. This workflow has been tested in simulation only.

The firmware initializes its own defaults at startup. Simulated stock 0.5 and v17 boots enabled the LED and selected filter 1, Route 3, flat EQ and a 0 dB playback offset. The defaults can differ from the records shipped in the BIN.

**Reset web app** reloads Pearl Control, closing the session and discarding unsaved edits and the selected file. It leaves the DAC unchanged.

## v17 DRE controls

Choose **Stock** to retain factory behavior or **DRE Off** to clear the DRE enable bit on both DACs during PCM playback. The forced On option has been removed. Older saved On settings load as Stock. Factory PCM initialization is unchanged.

## v16 shelf EQ

Each band can be a peak, low shelf or high shelf. The two shelf types use adjustable Q and occupy one band each. Existing peak presets keep their original format. The limits stay at six active bands with effects, ten in Standard mode and five in Extended mode.

To try a curve, download the [three-band example](controller/Black-Pearl-v16-shelf-test.txt) and choose **EQ → Import PEQ**. Review the graph and headroom before saving. **Shelf EQ** next to the firmware version confirms device support.

Before downgrading, export any presets that contain shelves. Earlier firmware ignores the entire preset if any band uses a shelf. The [v15 release](https://github.com/cheesyserg/blackpearlRE/releases/tag/v15) remains available.

## v15 independent volume

Open Pearl Control in Chrome or Edge. With headphones disconnected and playback paused, select **Volume → Independent volume → Apply changes**. Confirm the level before resuming playback. Linked volume is the default.

In Independent mode the DAC buttons and controller adjust both CS43131s in 0.5 dB steps. USB channel volume commands update the stored host levels for relinking. The DAC ignores those levels while Independent is on. Audio already scaled by a player or OS mixer stays scaled. The device keeps the channel trims and DSP headroom. Explicit USB master mute requests are handled, though the descriptors only advertise channel volume. Use the DAC buttons for level control.

The initial independent level is −50 dB or the quieter linked channel before trims, whichever is lower. The bottom step selects the codec's 0xff attenuation code. Returning to Linked can lower the playback offset to avoid a level jump. Read settings to see changes made with the buttons.

Applying independent settings saves the mode and current level in the existing DSP snapshot. The startup level is limited to −40 dB or quieter. Buttons alone do not write flash. A later DSP save includes physical button changes but excludes an uncommitted slider preview. A full reflash can erase settings.

### Editing a preset

**Pure bypass** locks the EQ editor and shows a flat 0 dB response. You can still export the current preset, including unsaved edits. To resume editing, turn off **Pure bypass** in **Effects** and apply the change. **Bypass effects** alone leaves PEQ available.

**Import PEQ** opens a Squiglink or Equalizer APO text export in the EQ editor. Review it before saving. Disabled filters are skipped. The DAC stores whole Hz, Q and gain in steps of 1/256, and 0–18 dB of headroom. A preamp of −6.3 dB becomes 7 dB of headroom. Without a preamp the editor estimates headroom.

Peak filters (PK) work on v15. Low and high shelves (LSQ and HSQ, exported as LSC and HSC) use adjustable Q and require shelf-capable firmware (v16 or later) to save. The controller can preview and export them offline. Shelf boost is limited to +12 dB.

The DSP page previews filters before headroom and effects. **Auto** estimates headroom. To replace just the working PEQ, disable **Use PEQ** and apply, select **Save PEQ**, then enable **Use PEQ** and apply. **Revert EQ** restores the saved bands. **Export EQ** downloads the editor bands as text.

## v14 audio fixes

This branch corrects 24-bit PCM padding, raw DSD conversion, silence detection and stereo volume changes from the hardware buttons. The controller, saved settings format and USB rate limits are unchanged. The [v13 release](https://github.com/cheesyserg/blackpearlRE/releases/tag/v13) remains available for rollback.

For a playback check, start at low volume. Play 24-bit PCM, pause through a few seconds of silence and resume. Set different left and right levels on the host, then tap and hold each volume button to check the balance away from the volume limits.

## Recovery and button diagnostics

Connect with no buttons pressed for normal playback. To start recovery on v13 through v19, hold **Play/Pause and Volume Up together** while connecting the DAC to a PC. Release both buttons after connecting. Windows should list **Black Pearl Recovery** as a USB HID device without a playback endpoint. Use the vendor updater to install the firmware. To exit without flashing, disconnect and reconnect without pressing either button.

This shortcut runs after board and button initialization, before loading DSP settings. It requires working startup code and USB hardware. It cannot restore a damaged bootloader.

If the DAC starts in playback mode instead, leave it connected. Close Pearl Control and the updater, then open the [button diagnostic](controller/Black-Pearl-v13-buttons.html) locally in desktop Edge or Chrome. The tool reads the first and last startup samples and the live button inputs. Unplugging clears the readings.

## Using Pearl Control

Open [Pearl Control](https://cheesyserg.github.io/blackpearlRE/) in desktop Chrome or Edge. **Try demo** runs with simulated data. The control panel also works offline from the ZIP on the [releases page](https://github.com/cheesyserg/blackpearlRE/releases).

1. Pause playback, lower the system volume and close other DAC utilities.
2. Select **Connect DAC** and choose the Black Pearl interface. The panel reads the current values from the device.
3. Adjust playback level, channel trim, PCM filter, LED or DSP settings. Select **Apply changes** and keep the DAC connected until verification finishes.
4. After changing playback modes, select the new output in Windows and check its volume before putting on headphones. Reconnect in Pearl Control to read the new mode.

The controller communicates directly with the DAC. The page has no analytics, remote scripts or upload service. The online update check contacts GitHub on request. Selected local BINs and audio profiles stay on your computer.

## Playback modes

| USB product | Bypass effects | Extended | UAC2 PCM ceiling | Active PEQ bands |
| --- | --- | --- | ---: | ---: |
| Black Pearl DSP | Off | Off | 96 kHz | 6 |
| Black Pearl Standard | On | Off | 192 kHz | 10 |
| Black Pearl Extended | On | On | 384 kHz | 5 |

**DSP** supports Natural Bass, Subwoofer, AnalogX, tube simulation, headphone crossfeed and differential surround. **Pure bypass** skips software processing while retaining the selected USB identity, playback limits, DAC volume and DRE selection. UAC1 playback is limited to 96 kHz.

DSP and Standard share a ten-band preset. DSP runs the first six active bands in file order. Extended has a separate five-band preset and starts flat. When importing a longer profile in Extended mode, choose the bands to keep. See [filter conversion, flash layout and HID protocol](firmware/target/VIPER.md).

DRE is experimental. Choose **Stock** for factory behavior or **DRE Off** to clear bit 0 of 0x0C0001 during PCM playback. Older saved On settings load as Stock. The firmware checks both chips on PCM startup. A successful readback confirms the register values only. To remove a saved override, select **Stock** and apply.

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

| Firmware image | SHA-256 |
| --- | --- |
| `Black-Pearl-0.5-v19-preview.bin` | `3deb0aaeaae3c640a99c53484f698f8fadf28caf50cc2a2afd3afdd2e788fdf3` |
| `Black-Pearl-0.5-v18-presets.bin` | `353a8750d74aab77a79e0f16cd09d9111c8d8b09343ada8ffcd1b7917fcf0222` |
| `Black-Pearl-0.5-v17-dre.bin` | `53cd3a73ad8be337eefe51a4f73838b71fb64c51322a9cb6843f9720bdda54ad` |
| `Black-Pearl-0.5-v16-shelves.bin` | `647f883b95919b8cf50fc2f7e06342361f274d9a8ec865c971153440b49ac311` |
| `Black-Pearl-0.5-v15-volume.bin` | `0232c24b1eb252873ce7b8b45845746b314c7c24ad20e5add5e13cbe0e42db53` |
| `Black-Pearl-0.5-v14-audio.bin` | `8e37699076290673878167337d69522e4fd150dff2f4aa86c6577ea89a6ce183` |
| `Black-Pearl-0.5-v13-recovery.bin` | `7bf39ef9b4991fbc29780f713ed25abf09aeac469cf3adcd47df198756e8c64e` |
| `Black-Pearl-0.5-DSP-v8.bin` | `6af6da0bb769b6c07ef15099ea20e2f38d0f7b70bb9603c8b2327478fa0972c1` |

## Tests

Run from the repository root. The host models need a C compiler with UBSan. The DSP and HID tests also need Node.js and Python with Unicorn 2.1.4.

```sh
make -C firmware check
make -C firmware test-dsp
bash tests/compare-viper.sh
node tests/peq.js
node tests/presets.js
node tests/updater.js
```

The comparison script uses GCC and G++ to check the embedded effects against the pinned upstream implementation. The updater tests use Node 22 or later and a simulated USB device. Run `node tests/test.js` to generate both controller and updater smoke tests. Open `tests/smoke.html` and `tests/updater-smoke.html` in Chrome or Edge and check the tab titles for the results.

### Publishing compatible releases

For each stable version, publish one Black Pearl 0.5 BIN with the version in the filename, for example `Black-Pearl-0.5-v16-shelves.bin`. Commit the same file under `docs/firmware/` in the release tag and deploy it with Pages. Keep the BIN binary in Git and update the narrow ignore exception. The browser discovers the latest stable tag using GitHub's release API and requires the asset digest. The Pages mirror and tagged raw file allow cross-origin downloads when GitHub's attachment redirect is blocked by the browser. Never substitute an older image if the latest download fails.

For optional differential tests, supply your own unmodified Black Pearl 0.5 image as `firmware/stock.bin` and run `make -C firmware test-reference`. The verifier checks its digest before running comparisons. The factory image, its disassembly and vendor updater are excluded.

## Source and attribution

- [Firmware](firmware/target/) contains the RV32 application, startup and interrupt assembly, drivers, DSP, linker script and verification tools. [Image inventory](firmware/target/COVERAGE.md) maps the original layout.
- [Pearl Control](docs/index.html) is the same self-contained page served by GitHub Pages. [Controller files](controller/) include the Windows launcher and a shelf test profile.
- [ViPERFX_RE](https://github.com/AndroidAudioMods/ViPERFX_RE/tree/eb65772bb01ef9040f8be034bd9315460f31394c/src/viper) provided the reference algorithms for the embedded effects. See [third-party notices](NOTICE.md).

This is an independent project. TRN and Cirrus Logic do not maintain this repository.
