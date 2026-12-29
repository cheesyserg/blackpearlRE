# Firmware internals

## Execution map

| File offset | Runtime address | Purpose |
| --- | --- | --- |
| 00000 | 48000000 | Reset and flash window |
| 01000 | 48001000 | CPU setup, GP 106c18 and SP 140000 |
| 01074 | 48001074 | SPI flash initialization and timing relocation |
| 01500 | 48001500 | 43 interrupt pointers |
| 015b0 | 480015b0 | Initialize eight-band filter template |
| 01640 | 48001640 | CS43131 clock profiles |
| 019c0 | 480019c0 | PCM rate, frame format and filter selection |
| 01e98 | 48001e98 | DSD format |
| 01f74 | 48001f74 | DAC output routing |
| 021ac | 480021ac | PCM channel attenuation |
| 0222c | 4800222c | Four coefficient banks |
| 02468 | 48002468 | DSD channel attenuation |
| 026bc | 480026bc | Dual PCM sequence |
| 028c0 | 480028c0 | Dual DSD sequence |
| 02a04 | 48002a04 | Codec mode callback |
| 02ab8 | 48002ab8 | Runtime gain callbacks, DSD at 2af8 |
| 02b70 | 48002b70 | Runtime filter selection |
| 02cbc | 48002cbc | I2C0 board preparation |
| 02d1c | 48002d1c | Codec registration and GPIO activation |
| 02d6c | 48002d6c | C application dispatch to RAM f4 and 428 |
| 035e4 | 480035e4 | External IRQ wrappers |
| 04554 | 48004554 | Full-speed device and UAC1 profiles |
| 0501c | 4800501c | UAC1 OUT data stage |
| 05468 | 48005468 | UAC2 playback, duplex and HID templates |
| 06150 | 48006150 | High-speed device and profile selection |
| 06264 | 48006264 | UAC2 OUT data stage |
| 06640 | 48006640 | Stack handoff |
| 0665c | 4800665c | Timer compare |
| 066c0 | 480066c0 | Machine trap |
| 067d8 | 480067d8 | DMA channel registers |
| 06890 | 48006890 | DMA enable and mask drivers at 6890 and 68c0 |
| 068fc | 480068fc | C interrupt bitmap enable |
| 06940 | 48006940 | C relocation using ROM 80318 and 80410 |
| 06a60 | 48006a60 | ADC gates and clock setup |
| 06e98 | 48006e98 | Capture configuration |
| 07f10 | 48007f10 | Volume trim and attenuation conversion |
| 07f90 | 48007f90 | I2C gate, rate and byte primitives |
| 08c58 | 48008c58 | USB address and power writes |
| 08d84 | 48008d84 | CPU sample unpacking |
| 088cc | 480088cc | Capture channel 4 and memory DMA |
| 08f00 | 48008f00 | Signed 24-bit biquad |
| 09990 | 48009990 | Serial port gate and clock shutdown at 9990 and 99ec |
| 0f948 | 00000000 | Executable SRAM, 92ce bytes |
| 0f948 | 00000000 | DAC register write |
| 0f9a8 | 00000060 | DAC register read |
| 0fa3c | 000000f4 | Application initialization |
| 0fd70 | 00000428 | Application tick |
| 0fe18 | 000004d0 | Clock setup |
| 10010 | 000006c8 | LED state and blink sequence |
| 101b0 | 00000868 | Playback transition, gain and bus service |
| 10654 | 00000d0c | Capture state machine |
| 10944 | 00000ffc | Stream synchronization and callbacks |
| 10ad0 | 00001188 | Application poll and deferred event dispatch |
| 10c34 | 000012ec | C dual output DMA configuration |
| 10cf4 | 000013ac | DMA interrupt body |
| 10ec4 | 0000157c | EQ table selection and cascade |
| 1253c | 00002bf4 | UAC1 setup entry |
| 128b0 | 00002f68 | Capture at 1,000 packets per second |
| 12d1c | 000033d4 | UAC2 setup entry |
| 131b8 | 00003870 | Capture at 8,000 packets per second |
| 146b4 | 00004d6c | I2C transaction primitives |
| 1554c | 00005c04 | DMA6 capture event |
| 15a64 | 0000611c | C producer and feedback update |
| 15e8c | 00006544 | Feedback and HID packet submission |
| 15fd8 | 00006690 | Capture packet transmission |
| 16110 | 000067c8 | EP7 receive and playback conversion |
| 165b0 | 00006c68 | EP5 OUT reports |
| 16718 | 00006dd0 | Standard control requests |
| 16e7c | 00007534 | EP0 next IN packet |
| 16ee4 | 0000759c | EP0 state machine |
| 17010 | 000076c8 | FIFO read |
| 1708c | 00007744 | FIFO write |
| 1726c | 00007924 | USB endpoint selection |
| 17290 | 00007948 | Indexed endpoint registers |
| 17404 | 00007abc | Prime capture |
| 1756c | 00007c24 | Feedback submission |
| 175b8 | 00007c70 | Feedback refresh after a clock change |
| 17610 | 00007cc8 | Capture DMA |
| 176f4 | 00007dac | Endpoint DMA descriptor setup |
| 178bc | 00007f74 | IN completion |
| 17900 | 00007fb8 | OUT completion, ring wrap and rearm |
| 17c34 | 000082ec | USB interrupt entry, handler at 82fc |
| 18884 | 00008f3c | Sleep and wake |
| 189e4 | 0000909c | Mono filter |
| 18a98 | 00009150 | Stereo filter |
| 18c20 | 00100000 | Initialized data, 64b0 bytes |
| none | 001064b0 | Zeroed BSS through 121f8f |

Addresses and sizes in this table are hexadecimal. The linker preserves
fixed call sites. start.S defines the image header and reset path.
registers.S preserves shared compiler prologues using t0 as the continuation.
constants.c reconstructs the flash tables and sram.c supplies initial SRAM,
including three 2048-word resampler banks and opaque unwind metadata.
The linker supplies the ten zero alignment bytes after SRAM code.
flash.c provides the flash bootstrap. The firmware link uses no binary slices.
Optional comparisons use a locally supplied stock.bin.
See [coverage](COVERAGE.md) for the original ranges and candidate entries.
The host C models one directory up remain separate.
Vector 24 enters 480036d8 and calls RAM 13ac for DMA. Vector 34 enters
480035e4 and reaches RAM 82ec for USB. The wrappers in vectors.S save context,
acknowledge at 10200004 and return via mret.

## Streaming and verification limits

EP7 and DMA completion paths call ring_update. A waiting stream starts
channels 2 then 7 when the packed producer reaches 2401 through 3599
sample words. Both read the same 19200-byte ring. The DMA2 remaining
count supplies the reader position. Every 10 or 80 ticks, levels below
1200 or above 3600 words adjust feedback by a cumulative 40 Hz per
update, or adjust the PLL by one step in alternate mode. The C feedback handler submits four bytes to the C
packet transport when endpoint 3 is available.

The reset smoke test stops at application entry. It models ROM services,
cold-start branches, the cycle counter and vendor operations. The relocated flash timing routine executes at SRAM address zero.
The differential test compares stock and compiled RV32 routines across
930 calls, including ordered channel starts, wraparound, phase gating,
feedback and PLL changes. Andes multiply-add and subtract semantics are
inferred. MMIO is passive memory with injected counters. No autonomous
DMA, USB host, interrupt timing, analog output or sustained playback
has been verified. Confirm boot and recovery on a recoverable test board
before considering deployment.

## Interrupt and application integration

interrupts.c implements the two interrupt bodies called by the reconstructed
context wrappers. DMA acknowledges channels in order 0, 1, 4, 2, 7, 5, 6, 3.
A repeated tick on channel 2 shuts down both ports and requests a refill.
USB snapshots bus, TX and RX flags before dispatch. EP6 updates five report
slots. EP3 submits feedback in state 3. The reset path preserves the high
halfword when updating the power byte.

application.c polls playback and capture in the recovered order and handles
deferred events 2 and 3. The linker places poll_inputs in spare flash following
relocate and several helpers in spare SRAM following ring_update. Consult
firmware.map for actual symbol locations. Absolute callback symbols at the
bottom of firmware.ld identify retained code. Names reflect call sites and
some peripheral meanings remain inferred.

irq_test.py compares 1,284 traces including all DMA pending masks with both
tick outcomes, combined USB flags, endpoint selection, port shutdown and
application dispatch. It compares non-stack writes and arguments at modeled
callback boundaries. It stops at the reset request on the non-returning path.
It substitutes returns for downstream callbacks, so it cannot establish their
side effects, interrupt latency or nested interrupt behavior. The ROM, assembly
context wrappers, application startup, endpoint payload handlers, audio class
requests, I2C and DAC sequences still need independent target-level verification.

## Startup, codec and USB integration

init.c binds the codec callbacks, loads board state, registers inputs and
starts the USB profile. codec.c uses addresses 0x31 and 0x33. The target
I2C driver retains the blocking hardware waits. A missing completion can
therefore hang the device. The bounded host model in ../i2c.c is separate.
The original PCM dispatcher leaves its rate code unwritten for unknown
rates. The C version defaults to the 48 kHz code for that case.

control.c handles FIFO access, EP0 packet progression, deferred addressing
and feedback submission. requests.c handles UAC1 and UAC2 IN and OUT setup.
The two profiles have separate response buffers. IN replies limit the byte
count to the requested length and source object size. The original sometimes
uses the host length directly. Unrecognized selectors can leave the original
reply buffer unchanged. This build avoids sending stale data in those cases.

payload.c implements the data-stage dispatchers at 4800501c and
48006264. In UAC1 a queued block takes precedence over selectors 8 to 10.
In UAC2 selector 10 takes precedence over the queued block. Complete words
are copied to the destination and the pending flag clears on nonzero length.
The UAC2 rate callback
recalculates feedback immediately. Runtime volume uses the signed trim
terms and 128-unit steps. format.c programs PCM and DSD serial formats,
loads the four coefficient banks with two skipped bytes in each bank,
and implements per-channel gain and runtime filter changes.

endpoint_dma.c handles feedback and HID packet setup, channel 0 and 1
descriptors, playback FIFO residuals, ring wrap and DMA restart. The stock
32-bit IN descriptor leaves several fields unwritten. This version chooses
four-byte widths and explicit word strides. This is an implementation
decision, not confirmed by a stock trace. Invalid zero sample strides also
skip rearming. See the experimental DRE section below.

## Board, enumeration and interrupt reconstruction

enumeration.c implements the standard setup dispatcher at 0x16718. The
status reply lives at GP minus 0x708 and interface settings at GP minus
0x6fc. profiles.c builds the full-speed and high-speed device,
qualifier and configuration responses using the five descriptor templates
in ../descriptors.inc. It patches runtime interface numbers and selects the
HID-only, playback or duplex buffer. The speed return preserves bit 4 of
the POWER register. Vendor dispatch runs in C. usb_io.c and usb_fifo.c implement indexed register accesses,
capture endpoint stop and rearm, resume, report submission, FIFO sizing and
CPU sample unpacking. A zero sample width returns early. The valid widths
are two, three and four bytes. The 24-bit path clears the low byte.

board.c implements codec callback binding, dual shutdown, clock and route
selection, pad control, ADC reads, the 8-band default template and timer
compare scheduling. events.c consumes pending playback and capture flags.
capture.c programs DMA registers, builds the ADC and endpoint transfers
and advances capture startup. GP plus 0x126b4 is the priming buffer.
The capture interrupt uses GP plus 0x12cb4. The ADC transfer reads
0x20170128. The common DMA driver writes the control word before the
transfer count and conditionally writes CSR 0x7cc.

adc.c covers clock gates, divider selection, four input paths, routing,
the 29-word configuration and shutdown at 0x6a60 through 0x72bb. It
retains inline Andes bitfield instructions where operand order is unusual.
The emulator models these fields using the surrounding register masks.
This assumption still requires hardware verification.

vectors.S implements the nested interrupt frames, acknowledgement stubs,
machine trap and timer interrupt. The verifier requires byte equality for
these regions including Andes instructions without assembler mnemonics.
The runtime exception callback is at 0x12e0. Hardware nesting and timing
have not been tested.

factory.c builds the entire flash tail including EXT, erased space, filter
banks and two 40-byte records. The first 31 Hz section has a distinct
coefficient tuple and signed parameter of -26. The scale, mode meanings,
active profile and remaining settings fields are unconfirmed. No EQ
settings were changed.

The generated inventory separates fixed replacement ranges from remaining
assembly and possible data. Several helpers occupy spare space in other
sections. Consult firmware.map for their actual locations. regions.txt records only the final alignment range.

## Flash, streaming and board routines

flash.c handles early SPI transactions, quad enable, header selection and
the timing routine copied into SRAM. power.c handles clock gates, sleep and
resume. services.c implements the signed playback requests, gain update,
delayed feedback restart and bus event callbacks. board.c now includes the
LED sequencer, PWM pads 5, 3 and 33, and audio rate and gain defaults.
The RGB names follow the argument order. Physical colors need a device check.

playback.c handles DoP markers, silence timing, EP7 and the DMA branch at
1,411,200 Hz. dsp.c includes byte conversion, EQ, gain, five-stage capture
filters and both packet schedules. At 44.1 kHz the schedules accumulate
44.1 or 5.5125 samples per interval, tracking completed frames separately.
The full-speed timer product is rounded to single precision before widening,
as in the original. The full-speed odd buffer filter uses the observed +24
byte offset while the packet pointer advances by 192 bytes.

## v14 playback fixes

The USB receive path expands each channel sample into one 32-bit word.
Silence detection scans the entire expanded packet and stops on the first
non-silent word. Empty and oversized packets leave the playback position
and silence timer alone. Raw DSD byte swapping takes a word count. The DMA
completion handler starts at the completed block, includes any FIFO tail
and converts the data before copying the wrapped portion to the ring start.

The volume keys now use both host channel levels. The louder level limits
the shared offset before the individual channel trims are applied. The last
step is shortened when necessary to reach the limit exactly.

Run `python3 firmware/target/playback_test.py` from the repository root
after the standalone build. These tests exercise the sealed image in
Unicorn with simulated FIFO reads and DMA completion. The high-rate DMA
cases are synthetic and do not change the USB rates offered to the host.

## Status LED polarity fix

The original disabled path illuminated every channel on the test board.
The disabled branch now selects high output on GPIOs 3, 5 and 33. Enabled
playback and effect code is unchanged. irq_test.py exercises 16 transitions
through the HID handler and application tick. Physical retesting is pending.

## Service dispatch and compatibility

control.c dispatches standard, class and vendor requests at the original
setup entry. audio_reports.c consumes ready audio reports, handles level,
EQ and settings updates, and returns completed reports to the application.
The reset handoff uses the original delay_ticks call. The assembly bridges
and all four service fragments have been removed from the standalone link.

This version intentionally omits unrestricted host memory and flash
transfers. EP0 stalls the unsupported transfer requests. The audio report
handler consumes unsupported commands without sending data or changing
settings. Vendor utilities depending on these operations may fail.
Internal settings reads and saves still use the ROM routines.
peripheral_test.py includes 311 compiled-image checks for vendor replies,
ignored reports, completion and reset, in addition to the differential tests.

Zero retained rows describes only the reference fragments. Handwritten
startup, trap frames, register helpers and inline Andes operations remain.


The C paths guard several invalid or zero lengths. The high-speed capture
scratch buffer allows up to 96 samples. Other assumptions include valid
format widths, standard capture rates and DMA buffer alignment. Capture
DMA channels 5 and 6 use the observed request IDs. Other copy channels
use zero for the request fields the original left unspecified.

signal_test.py exercises nine boot configurations and 192 DSP comparisons.
The filter tests compare operands, outputs and history under modeled Andes
semantics. The EP7 comparison records the limiter input and treats the
preserved opcode as a passthrough in both images. Sleep tests record WFI
and continue immediately. Neither test measures real timing or clipping.

device_test.py compares 1,040 traces and checks six IN handoffs. It models
Andes instructions and immediate I2C completion. Some callbacks are replaced
by recorders. audio_test.py separately compares 446 register and call traces
including clock ratios, filter writes, gain, setup replies, data callbacks,
endpoint programming and DMA completion. It tests the chosen 32-bit IN
layout against two explicit expected register sets. These tests do not
simulate a real USB host, concurrent hardware DMA or analog output.

board_trace.py compares 5,240 cases. Its model records DMA register
and CSR writes, simulates timer rollover and runs the capture configuration
path. For descriptor constructors it compares the set of bytes written and
their final values, allowing different store orders. Some downstream calls
are recorded without execution. See the [build guide](../../README.md)
for the optional differential tests.

## Math, board and settings reconstruction

arithmetic.c implements the integer-register binary64 ABI. mathlib.c and
exponents.c supply square root, scale, trigonometric kernels, range reduction
and power. coefficients.c builds the Q28 sections and ten rate banks.
arithmetic_test.py compares 10,026 results with stock. coefficient_test.py
compares 360 output tuples with the original RV32 routines and with a
second run using Python math for power, square root and trigonometry.
This checks the selected audio inputs. General math library behavior,
unusual precision modes and exceptional inputs remain partially verified.

clocks.c handles PLL trim and the two serial ports. timers.c implements the
key scanner, timer callbacks, feedback accounting and cycle delays. sensing.c
handles ADC sampling. buttons.c maps GPIO 15 and logical ADC key 40 to the
same HID slot. IDs 41 and 42 use the other two slots. IDs 43 and 44 step
the level on release and every tenth repeat. ID 45 toggles the USB profile
on hold. This mapping describes the firmware. Physical switch positions
and the presence of the SPI display path in panel.c need board confirmation.

input_eq.c, presets.c, resampler.c and capture_gain.c configure the serial
input, EQ, sample conversion and gain. storage.c reconstructs the flash ROM
calls and the two saved records. peripheral_test.py compares 356 traces,
including all ten preset selections and preset zero. It records lower-level
calls such as ROM writes, DMA setup and coefficient calculation. It also
tests the bounded eight-band restore separately on the compiled image.

### Known behavioral differences

In the emulator the original final bank loop at file offset 0x142dc continued
past the 0xbb4-byte settings record when its final marker was 2. The stock
comparison for init_events uses marker 1. The C path with marker 2 copies
only the 226 bytes starting at 0xad0 including the marker, leaving two
padding bytes clear. The separate factory-data test checks the output and
the write boundary. ROM behavior and the original termination condition
remain unconfirmed on the device.

Band reports are limited to ten banks of ten sections or one bank of eight
sections. Unsupported indices are ignored. This build changes timing, code
placement and stack use. The tests cannot establish real-time performance,
flash persistence after power loss or behavior on physical hardware.

## Experimental DRE control for both CS43131s

Stock on first boot. The six bytes of session state at 0x33c8 are initialized
by the existing SRAM image copy. GNU ld warns about a mixed RWX segment
because this writable state shares instruction SRAM with executable code.
Pearl Control saves the requested DRE choice with the DSP settings. The LED polarity fix is retained.

The [CS43131 data sheet](https://jp.cirrus.com/docs/ds/cs43131-datasheet.pdf)
lists DRE_EN in Table 3-6 without a public bit assignment. The
[corrected discfw patch](https://github.com/olegantonyan/discfw/commit/333540e2ce2d280fc535ac2b4568ca3a3bf56aa1)
identifies 0x0c0001 as DRE_EN. DRE Off clears bit 0 on both DACs.
Stock preserves the factory state or restores each saved bit.
The analog effect remains unconfirmed on Black Pearl hardware.
Test with headphones disconnected and volume low.

Version query with DRE? at report offsets 12..15 returns DRE plus byte 1
at 16..19. Report 75 command 30 SET requires that response tag at 12..15.
Byte 4 selects Stock (0) or DRE Off (1). SET ignores other values.
Saved legacy On (2) loads as Stock. GET returns the requested
choice, last result code and match mask at 4..6. Offsets include report ID.
See dre.c for status values. Read settings reports the last initialization,
not a live I2C transaction. A request can remain pending or fail.

At PCM setup the firmware checks IDs and test-page access on both devices,
preserves other bits, and checks 0x31 and 0x33 independently. A mismatch
triggers an attempt to restore both. The selection is retried at subsequent
PCM starts. Stock restores the originally sampled bits. DSD setup does not
write the override. Select and apply Stock after a rollback error before cycling power. The existing
I2C controller waits for completion without a timeout or NACK reporting.
dre_test.py executes the built image with simulated DAC registers. Real
register accessibility, analog effect, timing and playback require bench tests.

## DSP v8

See [VIPER.md](VIPER.md) for the current DSP path, limits and tests.
