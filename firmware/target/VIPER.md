# Black Pearl DSP v8

Based on [AndroidAudioMods/ViPERFX_RE](https://github.com/AndroidAudioMods/ViPERFX_RE/tree/eb65772bb01ef9040f8be034bd9315460f31394c/src/viper)
at eb65772bb01ef9040f8be034bd9315460f31394c. Credit to the ViPERFX_RE authors.
See the upstream module/LICENSE included as VIPER-MODULE-LICENSE. The upstream
project is a reverse-engineered implementation. This is an independently
compiled embedded adaptation of the algorithms, not an Android driver.

The firmware uses Natural Bass and Subwoofer, all three AnalogX models,
and Differential Surround through 96 kHz PCM. Removed Pure Bass+.
The native float32 comparison against upstream covers the four PCM rates.
Run bash tests/compare-viper.sh in the full source tree. Cases 0 and 2
use the upstream bass enum. The device enum is 0 and 1 respectively.

## USB modes

Option 18 uses one write to switch both controls and reattach USB once.
UAC2 playback and active PEQ limits apply for the whole selected mode.

| Value | Mode | Maximum | Active bands |
| --- | --- | --- | --- |
| 0 | Effects | 96 kHz | 6 |
| 1 | Bypass effects (factory default) | 192 kHz | 10 |
| 2 | Bypass effects with extended rates | 384 kHz | 5 |

The USB clock range and SET_CUR use the same limit. A switch that
excludes the current rate selects 48 kHz until the next host request.
UAC1 remains limited to 96 kHz. Capture is independent. Pure bypass
skips DSP without changing the rate list. Native and imported PEQ both
skip identity sections and stop at the mode limit in preset order.
Standard and Effects share a ten-band preset. Extended reads its own
five-band record. An empty or disabled Extended slot plays flat. Both
slots use the v5 record layout. Mode changes read flash without saving.
Run target/rate_test.py and target/effects_test.py against the sealed
image. These tests do not measure real-time performance.

## Imported PEQ

The editor accepts native PEQ text with peak and shelf filters.
Estimated headroom samples the partial cascade at 2049 frequencies
for each rate. Allow margin for transients. Native PEQ handles attenuation
and filtering before any optional effects. Unity sections are skipped.
Run node tests/presets.js and python tests/check_reports.py.

HID DSP tag version 7. Command 31 selects an option at byte 5 with a
16-bit value at byte 8 including the report ID. Byte 6 reports whether
a profile is present. Command 32 transfers four 32-byte chunks at byte 8.
Use index 0 through 3 in order and send index 4 to commit while disabled.
Read back indices 0 through 3 to verify.

On v16 a version GET containing ASCII PEQ? at byte 20 returns PEQ and
version byte 1 at byte 24 (offsets include report ID). The low 13 bits
of the Q word hold Q times 256, from 26 to 7680. The upper three bits
select peak (0), low shelf (1) or high shelf (2). Other tags are rejected.
Peaks keep the previous format. Older builds ignore a saved profile
containing shelves. Shelves use beta = sqrt(A) sin(w0) / Q and accept
-18 to +12 dB so the signed Q28 coefficients fit. Each uses one normal
biquad stage, with no change to playback processing or flash size.

The 128-byte record contains
56 bytes for the UTF-8 filename, ten native little-endian Hz, tagged Q,
signed Q8.8 dB triples, then count, enabled, headroom and filename length
at offsets 116 through 119. The device sets magic and a 32-bit FNV-1a
check. Boot ignores invalid records. The two records use separate sectors at offsets 0x3a000 and 0x3b000
in erased factory padding. Flash behavior still needs hardware confirmation.
Losing power during erase or programming may lose the preset being written.
Changing selection or headroom writes the record again. Avoid rapid saves.

## v18 preset library

The 32 named snapshots are separate from the active PEQ and settings records.
Firmware reserves offsets 0x20000 through 0x2ffff in erased factory padding,
outside the CPU update and settings reset ranges. Four adjacent slots share
two 4 KiB sectors. Each sector starts with a 780-byte record containing the
32-bit BP8 version 1 tag, generation, four 192-byte payloads and FNV-1a over
the preceding 776 bytes. The newest valid copy wins. Save writes the other
sector. An empty group reads as zeroes. Reads never trigger a write.

Including the report ID, version GET with BP8? at offset 56 returns BP8
and version 1 at offset 60. Command 32 uses tag 0x01385042 at offset 40,
index 128–159 at offset 5 and chunk 0–5 at offset 6. Data starts at offset
8. SET chunk 6 commits only after six ordered chunks and a matching FNV-1a
at offset 8. GET echoes the tag at 44. The controller verifies every byte.

Each payload holds a UTF-8 byte count at 0, up to 64 name bytes at 1
(16 Unicode code points), filter count at 65, ten 6-byte filter records
at 66, and 19 little-endian 16-bit DSP options at 126 in command 31 order.
Bytes 164–187 are reserved and zero. FNV-1a at 188 covers bytes 0–187.
The browser validates before recall and uses the working profile and DSP
protocols above. Recall is a sequence of writes. If interrupted, reconnect
and recall again. The library remains unchanged.

## Memory

The v19 PCM queue holds 25,088 expanded words (98 KiB). The first
12,800 words start at 0x123000. The next 12,288 words use the playback
buffer area from 0x10d000 to 0x118fff. Compile-time checks keep the
largest expanded USB packet and capture priming area outside that range.
The 10,000-byte DSP NOLOAD section starts at 0x12f800 below the stack
margin at 0x132000. The DSP section includes 256 bytes for the saved
and staged records and 12 for the button diagnostics. The 256 KiB
image and CPU extent are unchanged. The existing mixed-permission linker
warning remains for relocated SRAM. Test real-time deadlines on hardware.

## PCM startup in v19

Normal idle behavior applies on every stream. The controller no longer
offers standby policies and firmware ignores the old policy byte.

PCM SET_INTERFACE requests start codec preparation before acknowledging
the status stage. The polling loop and millisecond waits check a 39 ms
fallback deadline. Both chips share their clock and routing settling
intervals. High-speed PCM no longer skips the first 1,000 packets.

On a PCM stall, the watchdog stops both readers and resets the producer
immediately. A packet received before the main loop handles shutdown
therefore starts at the new cursor. Shutdown does not rewind it again.

If the host resumes with silent packets, the first one requests setup.
Initial zero packets are skipped during setup until the first signal.
After that, the queue preserves pauses as well as the opening samples.

While the converters start, firmware retains incoming PCM and primes
the DMA ring with zeros. Only silence actually committed to the ring
counts toward the 32 ms lead-in. When both readers start, the queue
exchanges its oldest samples for arriving samples at the USB packet
cadence. This adds latency for the duration of the stream. The host
must keep sending packets for the buffered tail to play.

At 192 kHz the queue holds about 65 ms of stereo audio. The lead-in
shortens if necessary to protect the opening. If setup outlasts all
available capacity, new packets can still be lost. Verify timing and
analog output on hardware, including rapid pause and resume.

## Persistent DSP settings in v7

Pearl Control verifies live changes and uses command 31 index 19 to
save a snapshot before a potential USB reconnect. The low two bits of
the 16-bit receipt specify the next startup mode. The upper bits are a
nonzero transaction number. GET returns the receipt after verified
programming or an unchanged save, and zero on a failed save.

Two 52-byte records alternate between erased sectors at offsets 0x3c000
and 0x3d000. Startup checks version, ranges and FNV-1a checksum and uses
the newest valid sequence. With no valid record, factory defaults apply.
DRE stores the requested selection only. The hardware checks run again
at PCM initialization. The two PEQ records still own their enable flags
and headroom. The snapshot stores separate fallback headroom values for
empty slots. Saving a new startup mode does not rewrite either PEQ slot.

Flash operation and power loss behavior are simulated in tests/check_reports.py.
Verify on the physical DAC before relying on saved settings. A full
firmware reflash may erase all records.

## USB identity in v8

The firmware prepares the two SRAM string descriptors before initial
USB attachment and while detached on a rate policy change. The base
14-character factory serial gets one fixed suffix (D, S or X) for
Black Pearl DSP, Black Pearl Standard or Black Pearl Extended. IDs
3302:43e8 and the v7 HID tag and storage format remain unchanged.
Pure bypass does not affect identity. Only one mode is attached at a
time. rate_test.py checks all transitions and partial EP0 descriptor
reads. Verify Windows endpoint separation and independent remembered
formats on hardware. Windows can select a new default output or volume.


## Independent volume in v15

All offsets below include the report ID at byte 0. In command 12 GET,
send VOL? at byte 48. Firmware returns VOL and version byte 1 at byte 52.
Only after this handshake, use command 34 with VOL and version byte 1
at byte 48. A GET echoes the version tag at byte 52. Byte 5 selects
mode (0) or attenuation (1). Byte 4 carries the value. Mode 0 links
USB levels and mode 1 selects independent output. Attenuation is an
unsigned count of half-dB steps from 0 to 120. Code 120 selects 0xff
on the CS43131. A level write while linked is ignored, as is an offset
write through legacy command 3 while independent.

The 52-byte settings record reuses the previously zero PEQ mirror
at values[5]. The two PEQ records continue to own actual PEQ selection.
Zero restores linked mode. 81 through 121 restore independent mode
at 80 through 120 attenuation steps. Earlier firmware may reject
independent snapshots. Revert to Linked and apply before downgrading.

## v19 device preview

Version GET with PRV? at offset 28 returns PRV version 1 at 32, including
the report ID in both offsets. Command 35 requires that version tag at 28.
Byte 5 selects PCM filter (0) or amplifier (1). SET takes a zero-based
filter index 0–4 or topology 0–1 at byte 4. GET returns the effective
value at 4 and the tag at 32. This verifies the requested configuration,
not physical I2C readback. Playback restart is requested only on a change.

The two overrides are in initialized SRAM outside the board record.
Commands 17 and 29 still read the board values and schedule persistence
on SET. A matching commit clears the override without another restart.
A preview equal to the board value clears that override without scheduling
a save. On reconnect, Pearl Control compares both readbacks and offers
Apply or Discard for outstanding changes.

## Fade-in investigation

Natural Bass and Subwoofer multiply the input by v.fade before filtering.
vip_init resets the envelope and sets its step to 1/sample rate per stereo
frame. The simulated 48 kHz Natural Bass probe in effects_test.py measures
half amplitude at 500 ms and full amplitude at one second. AnalogX separately
mutes the first quarter second. Changes that mark fx.dirty and PCM restarts
can retrigger both. Disabling Bass and AnalogX isolates those two paths.

Idle detection in playback.c and events.c can reset playback after silence.
It does not calculate the Bass ramp. Compare continuous playback, restart
after silence and Pure bypass on hardware before attributing a remaining
fade to power management. A separate Bass fade switch could initialize
the envelope at unity, but would need transient testing. No startup
protection, fade or power policy was changed for v19.
