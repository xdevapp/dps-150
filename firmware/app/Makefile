# make all testpc: build both firmware images and run every check on the PC. No target here talks to an instrument.
#   make test fw     DPS-150:  checks, then build/DPS-150.bin
#   make test150p    DPS-150P: checks; make fw150p: build/DPS-150P.bin
#   make testpc      the Python library and the MCP server against the instrument simulated on the PC
#   make shots       every screen as PNG in build/shots/
# Needs gcc, arm-none-eabi-gcc with newlib-nano, cargo, python3 with the packages from ../pc/requirements.txt.
# Optional files beside this one: local.mk may set any variable that is assigned with ?= below, and UNIT150P_FLAGS.
.DEFAULT_GOAL := all
B := build
-include local.mk
CARGO ?= cargo
CORE := $(wildcard core/*.c)
PORT := $(filter-out core/device.c core/fmt.c,$(CORE))     # the files that have a counterpart in the reference
WARN := -std=c11 -Wall -Wextra -Werror -Wdouble-promotion -Wconversion -Wno-sign-conversion
FP := -ffp-contract=off
ARM := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -ffunction-sections -fdata-sections
# the reference: opendps150 v0.2.1, the C code is compared with it (tests/ref/Cargo.toml names the same directory)
OPEN ?= ../third_party/opendps150
PY ?= $(or $(abspath $(wildcard ../.venv/bin/python)),python3)
STOCK := $(OPEN)/dps-core/testdata/stock_settings_page.bin
# settings pages the conversion checks read
PAGES ?= $(STOCK)
# flash contents for the checks and the emulator: made by tests/mkflash.py, no factory code in them
FLASH150 ?= $(B)/flash150.bin
P150_FLASH ?= $(B)/flash150p.bin
REF := $(B)/ref/release/libdps_ref.a

LOOK := -DFN_TEXT_CHECK=text_seen
FN := -DFN_LEVEL=1 -I../fnui/include -I../fnui/fonts
TESTS := $(B)/diff_power $(B)/diff_logic $(B)/diff_power-san $(B)/diff_logic-san
HOST := $(WARN) -Wno-conversion -Wno-double-promotion $(FP) -Icore
LIBS := $(REF) -lm -lpthread -ldl

.PHONY: all test fw emu emu-settings emu-power run-unit clean $(TESTS:%=run-%)
all: test fw emu fw150p test150p
test: $(TESTS:%=run-%) run-unit
UNIT := $(CORE) $(wildcard ui/*.c ../fnui/src/*.c ../fnui/fonts/*.c)
$(B)/unit: tests/unit.c $(wildcard tests/*.h) $(UNIT) $(wildcard core/*.h ui/*.h)
	@mkdir -p $(B)
	$(CC) -std=c11 -Wall -Wextra -Werror $(FP) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Icore -Iui $(LOOK) $(FN) $(UNIT) $< -lm -o $@
run-unit: $(B)/unit
	$< $(B) $(firstword $(PAGES))
emu: emu-settings emu-power emu-update
emu-update: $(B)/DPS-150.bin                                     # the updater and power cuts in the middle of an update
	$(PY) tests/emulate_update.py $< $(B)/DPS-150.elf $(B)/updater.elf
emu-settings emu-power: emu-%: $(B)/DPS-150.bin $(FLASH150)     # needs the Python package unicorn
	$(PY) tests/emulate.py $* $< $(B)/DPS-150.elf $(B)/emu_$*.ppm $(FLASH150)
$(TESTS:%=run-%): run-%: %
	$< $(if $(findstring power,$@),$(PAGES))
$(REF): tests/ref/src/lib.rs tests/ref/Cargo.toml $(wildcard $(OPEN)/dps-core/src/*.rs)
	cd tests/ref && $(CARGO) build -q --release --target-dir ../../$(B)/ref
$(B)/%-san: tests/%.c tests/common.h $(PORT) $(wildcard core/*.h) $(REF)
	$(CC) $(HOST) -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all $(PORT) $< $(LIBS) -o $@
$(B)/%: tests/%.c tests/common.h $(PORT) $(wildcard core/*.h) $(REF)
	$(CC) $(HOST) -O2 $(PORT) $< $(LIBS) -o $@

$(B)/flash150.bin: tests/mkflash.py $(STOCK)
	@mkdir -p $(B)
	$(PY) $< 150 $@ $(STOCK)
$(B)/flash150p.bin: tests/mkflash.py
	@mkdir -p $(B)
	$(PY) $< 150P $@

# ---- firmware for the DPS-150
TU := third_party/tinyusb/src
SRC := $(CORE) $(wildcard ui/*.c) $(wildcard hw/*.c)
# the link order is fixed here: with another order the image works the same but its sha256 differs
TUSB := tusb.c portable/synopsys/dwc2/dwc2_common.c portable/synopsys/dwc2/dcd_dwc2.c device/usbd.c common/tusb_fifo.c class/cdc/cdc_device.c
EXT := $(wildcard ../fnui/src/*.c ../fnui/fonts/*.c) $(TUSB:%=$(TU)/%)
INC := -Icore -Iui -Ihw -isystem $(TU) $(FN)
FWO := $(SRC:%.c=$(B)/arm/%.o) $(patsubst %.c,$(B)/arm/ext/%.o,$(subst ../,,$(EXT)))
# the updater: a program that runs from RAM, carried inside the DPS-150 image (hw/updater)
UPDO := $(patsubst %.c,$(B)/upd/%.o,hw/updater/main.c hw/startup.c hw/board.c hw/usb.c hw/flash_ops.c core/update.c core/config.c core/fmt.c)
$(B)/upd/%.o: %.c $(wildcard core/*.h hw/*.h)
	@mkdir -p $(@D)
	arm-none-eabi-gcc $(ARM) $(WARN) $(FP) $(INC) -DUPDATER -c $< -o $@
$(B)/updater.elf: $(UPDO) $(TUSB:%.c=$(B)/arm/ext/$(TU)/%.o) hw/updater/updater.ld Makefile
	arm-none-eabi-gcc $(ARM) -nostartfiles --specs=nano.specs -Wl,--gc-sections,-Map=$(B)/updater.map,--fatal-warnings,--no-warn-rwx-segments -T hw/updater/updater.ld $(filter %.o,$^) -o $@
$(B)/updater.bin: $(B)/updater.elf
	arm-none-eabi-objcopy -O binary $< $@
	arm-none-eabi-size $<
$(B)/arm/hw/flash.o: $(B)/updater.bin
$(B)/arm/hw/flash.o: INC += -Wa,-I$(B)
fw: $(B)/DPS-150.bin
$(B)/DPS-150.bin: $(B)/DPS-150.elf
	arm-none-eabi-objcopy -O binary $< $@
	arm-none-eabi-size $<
	python3 $(OPEN)/tools/check_image.py $@
$(B)/DPS-150.elf: $(FWO) hw/link.ld Makefile
	arm-none-eabi-gcc $(ARM) -nostartfiles --specs=nano.specs -Wl,--gc-sections,-Map=$(B)/DPS-150.map,--fatal-warnings,--no-warn-rwx-segments -T hw/link.ld $(FWO) -lm -o $@
$(B)/arm/ext/fnui/%.o: ../fnui/%.c
	@mkdir -p $(@D)
	arm-none-eabi-gcc $(ARM) -std=c99 $(FN) -c $< -o $@
$(B)/arm/ext/third_party/%.o: third_party/%.c hw/tusb_config.h hw/at32f415.h
	@mkdir -p $(@D)
	arm-none-eabi-gcc $(ARM) -std=c11 $(INC) -c $< -o $@
$(B)/arm/%.o: %.c $(wildcard core/*.h ui/*.h hw/*.h)
	@mkdir -p $(@D)
	arm-none-eabi-gcc $(ARM) $(WARN) $(FP) $(INC) -c $< -o $@
# ---- DPS-150P: the same files with -DBOARD_DPS150P.
.PHONY: fw150p test150p run-unit150p emu150p emu150p-power emu150p-ranges emu150p-settings emu150p-start
P150 := -DBOARD_DPS150P
EXTO := $(patsubst %.c,$(B)/arm/ext/%.o,$(subst ../,,$(EXT)))
P150_LINK = arm-none-eabi-gcc $(ARM) -nostartfiles --specs=nano.specs -Wl,--gc-sections,--defsym=_app_end=0x0803E800,--fatal-warnings,--no-warn-rwx-segments -T hw/link.ld $(filter %.o,$^) -lm -o $@
fw150p: $(B)/DPS-150P.bin
$(B)/DPS-150P.elf: $(SRC:%.c=$(B)/arm150p/%.o) $(EXTO) hw/link.ld Makefile
	$(P150_LINK)
$(B)/DPS-150P.bin: %.bin: %.elf
	arm-none-eabi-objcopy -O binary $< $@
	arm-none-eabi-size $<
	python3 $(OPEN)/tools/check_image.py $@
$(B)/arm150p/%.o: %.c $(wildcard core/*.h ui/*.h hw/*.h)
	@mkdir -p $(@D)
	arm-none-eabi-gcc $(ARM) $(WARN) $(FP) $(INC) $(P150) -c $< -o $@
$(B)/unit150p: tests/unit150p.c $(wildcard tests/*.h) $(UNIT) $(wildcard core/*.h ui/*.h)
	@mkdir -p $(B)
	$(CC) -std=c11 -Wall -Wextra -Werror $(FP) $(P150) $(UNIT150P_FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Icore -Iui $(LOOK) $(FN) $(UNIT) $< -lm -o $@
run-unit150p: $(B)/unit150p $(P150_FLASH)
	$< $(B) $(P150_FLASH)
test150p: run-unit150p emu150p
emu150p: emu150p-power emu150p-ranges emu150p-settings emu150p-start
emu150p-power emu150p-ranges emu150p-settings emu150p-start: emu150p-%: $(B)/DPS-150P.bin $(P150_FLASH)
	$(PY) tests/emulate.py $* $< $(B)/DPS-150P.elf $(B)/emu150p_$*.ppm $(P150_FLASH) 150P
clean:
	rm -rf $(B)
# ---- the instrument simulated on the PC (tests/sim.c); the Python library and the MCP server are checked against it
SIM_CC := $(CC) -std=c11 -Wall -Wextra -Werror $(FP) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Icore -Iui $(FN)
$(B)/sim: tests/sim.c $(UNIT) $(wildcard core/*.h ui/*.h)
	@mkdir -p $(B)
	$(SIM_CC) $(UNIT) $< -lm -o $@
$(B)/sim150p: tests/sim.c $(UNIT) $(wildcard core/*.h ui/*.h)
	@mkdir -p $(B)
	$(SIM_CC) $(P150) $(UNIT) $< -lm -o $@
PC_PARTS := library legacy auto
.PHONY: testpc $(PC_PARTS:%=testpc-150-%) $(PC_PARTS:%=testpc-150p-%)
testpc: $(PC_PARTS:%=testpc-150-%) $(PC_PARTS:%=testpc-150p-%)       # make -j6 testpc
$(PC_PARTS:%=testpc-150-%): testpc-150-%: $(B)/sim
	$(PY) tests/pc.py $< $(STOCK) $*
$(PC_PARTS:%=testpc-150p-%): testpc-150p-%: $(B)/sim150p $(P150_FLASH)
	$(PY) tests/pc.py $< $(P150_FLASH) $*
# ---- the screens of the unit checks as PNG files, for the documentation
.PHONY: shots
shots: run-unit run-unit150p testpc-150-library
	$(PY) tests/shots.py $(B) $(B)/shots
