# Native test of the game code in ../source: compiled for the PC, with a simulation of the Vectrex BIOS,
# hardware and cartridge PIC in sim/, it shows the logo, the credits and a demo, then plays all levels
# from the level select with the moves of solutions.txt, under valgrind, and with AddressSanitizer and
# UndefinedBehaviorSanitizer.
#
#   make            builds and runs both tests
#   make valgrind   valgrind memcheck: uninitialized values, invalid stack and heap accesses
#   make asan       AddressSanitizer, which also finds accesses outside of global arrays, which valgrind
#                   can't see, and UndefinedBehaviorSanitizer
#   make svg        SVG images of the screens in build/svg: logo, credits, level select, each level
#   make clean
#
# The game sources are not changed. bloxorz.c, level.c and block.c are copied to build/src with their
# fixed Vectrex addresses, like (uint8_t *)0xc81b, rewritten to the simulated memory sim_mem. The level
# data is compiled once per bank, with its symbols renamed to bank0_ and bank1_, and the simulated PIC
# switches the data the game sees like the cartridge switches the ROM banks. The 6809 assembler modules
# are left out; sim/sim.c has C versions of their functions the game calls.
#
# This does not test the 6809 specifics: the 8 bit int of -mint8, the 1 KB of RAM with the stack, the
# timing. The RAM layout is checked with the C# emulator, see godot/Scripts.

SRC := ../source
GAME := bloxorz level block
SIM := sim test
BANKS := 0 1

CC := gcc
# no PIE: the block animation tables of blockAnims.h are in .text, ROM on the Vectrex
CFLAGS := -std=gnu99 -g -O0 -fno-inline -fno-pie
GAME_FLAGS := -include sim/sim.h -Isim -I$(SRC) -w
SIM_FLAGS := -Wall -Wextra -Werror
# left shift of negative values: the line list code doubles signed deltas with <<, defined on gcc6809
ASAN_FLAGS := -fsanitize=address,undefined -fno-sanitize-recover=all -fno-sanitize=shift-base -fno-omit-frame-pointer

# the fixed addresses: (type *)0xNNNN to (type *)&sim_mem[0xNNNN]
REWRITE := sed -E 's/\((volatile )?([a-z0-9_]+) \*\) *0x([0-9a-fA-F]{4})/(\1\2 *)\&sim_mem[0x\3]/g'

.PHONY: test valgrind asan svg clean
test: valgrind asan

valgrind: build/valgrind/bloxorz
	valgrind -q --error-exitcode=1 --track-origins=yes $<

asan: build/asan/bloxorz
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1 $<

svg: build/valgrind/bloxorz
	mkdir -p build/svg
	BLOXORZ_SVG=build/svg $<

# with a #line, so the messages and the debugger show the original file, the line numbers stay the same
build/src/%.c: $(SRC)/%.c
	@mkdir -p $(@D)
	{ echo '#line 1 "$<"'; $(REWRITE) $<; } > $@

# $(1): variant, $(2): its flags
define variant
build/$(1)/%.o: build/src/%.c sim/sim.h sim/vectrex.h $(wildcard $(SRC)/*.h)
	@mkdir -p $$(@D)
	$$(CC) $$(CFLAGS) $(2) $$(GAME_FLAGS) -c $$< -o $$@
	objcopy --weaken-symbol=drawField --weaken-symbol=Draw_VLpo $$@

build/$(1)/sim_%.o: sim/%.c sim/sim.h sim/vectrex.h
	@mkdir -p $$(@D)
	$$(CC) $$(CFLAGS) $(2) $$(SIM_FLAGS) -c $$< -o $$@

build/$(1)/bank%.o: $(SRC)/leveldata.c $(SRC)/../leveldata0.c $(SRC)/../leveldata1.c $(SRC)/level.h
	@mkdir -p $$(@D)
	$$(CC) $$(CFLAGS) $(2) $$(GAME_FLAGS) -DBANK=$$* -c $$< -o $$@.tmp
	nm -g --defined-only $$@.tmp | awk '{ print $$$$3, "bank$$*_" $$$$3 }' > $$@.syms
	objcopy --redefine-syms=$$@.syms $$@.tmp $$@
	rm $$@.tmp $$@.syms

build/$(1)/bloxorz: $(GAME:%=build/$(1)/%.o) $(SIM:%=build/$(1)/sim_%.o) $(BANKS:%=build/$(1)/bank%.o)
	$$(CC) $(2) -no-pie -o $$@ $$^
endef

$(eval $(call variant,valgrind,))
$(eval $(call variant,asan,$(ASAN_FLAGS)))

.PRECIOUS: build/src/%.c

clean:
	rm -rf build
