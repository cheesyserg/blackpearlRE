.DEFAULT_GOAL := standalone
CC ?= gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror
RVCC ?= riscv64-unknown-elf-gcc
RVFLAGS = -march=rv32imac -mabi=ilp32 -ffreestanding -Os
SOURCES = dac.c controls.c panel.c audio.c usb.c endpoints.c dma.c i2c.c
.PHONY: check rv32
check:
	$(CC) $(CFLAGS) -fsanitize=undefined $(SOURCES) test.c -o /tmp/pearl-test
	/tmp/pearl-test
	$(CC) $(CFLAGS) -fsanitize=undefined $(SOURCES) board_test.c -o /tmp/pearl-board-test
	/tmp/pearl-board-test
	$(CC) $(CFLAGS) -fsanitize=undefined $(SOURCES) transport_test.c -o /tmp/pearl-transport-test
	/tmp/pearl-transport-test
rv32:
	$(RVCC) $(CFLAGS) $(RVFLAGS) -nostdlib -r $(SOURCES) -lgcc -o pearl-c.o
	riscv64-unknown-elf-size pearl-c.o
	riscv64-unknown-elf-nm -u pearl-c.o



BOOTFLAGS = -march=rv32imafc_zicsr_zifencei -mabi=ilp32 -Os -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -msmall-data-limit=0 -mno-relax
TARGET_SRC = target/viper.c  target/effects.c target/dre.c target/sram.c target/registers.S target/constants.c \
             target/audio_reports.c target/capture_gain.c target/storage.c target/resampler.c \
             target/panel.c target/input_eq.c target/presets.c target/buttons.c target/volume.c \
             target/start.S target/vectors.S target/exponents.c target/mathlib.c \
             target/sensing.c target/coefficients.c target/arithmetic.c target/clocks.c \
             target/timers.c target/power.c target/services.c target/playback.c \
             target/usb_board.c target/reports.c target/serial.c target/dsp.c \
             target/flash.c target/start.c target/init.c target/interrupts.c \
             target/events.c target/application.c target/codec.c target/control.c \
             target/requests.c target/format.c target/payload.c target/endpoint_dma.c \
             target/factory.c target/usb_fifo.c target/usb_io.c target/adc.c \
             target/board.c target/profiles.c target/enumeration.c target/capture.c \
             target/stream.c target/recovery.c

target/firmware.elf: $(TARGET_SRC) descriptors.inc target/stream.h target/device.h target/firmware.ld Makefile
	$(RVCC) $(BOOTFLAGS) -fno-strict-aliasing -fno-jump-tables -Wall -Wextra -Werror -nostdlib -T target/firmware.ld -Wl,--no-relax,-Map,target/firmware.map $(TARGET_SRC) -o $@

target/unsealed.bin: target/firmware.elf
	riscv64-unknown-elf-objcopy -O binary $< $@

.PHONY: standalone
standalone: target/unsealed.bin
	python3 target/verify.py --standalone

.PHONY: test-dsp test-reference
test-dsp: standalone
	python3 target/recovery_test.py
	python3 target/playback_test.py
	python3 target/dre_test.py
	python3 target/effects_test.py
	python3 target/rate_test.py
	python3 ../tests/check_reports.py
	node ../tests/ddc_response.js

# Optional differential tests require a local copy of Black Pearl 0.5.
test-reference: standalone stock.bin
	python3 target/verify.py
	python3 target/emulate.py
	python3 target/irq_test.py
	python3 target/device_test.py
	python3 target/audio_test.py
	python3 target/board_trace.py
	python3 target/signal_test.py
	python3 target/arithmetic_test.py
	python3 target/coefficient_test.py
	python3 target/peripheral_test.py
