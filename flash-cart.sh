#!/bin/bash
# Writes the ROM image to the cartridge's flash with Vide/flashrom.sh, by default the committed
# Vide/bloxorz.bin: checks the cartridge PIC and its EEPROM, clears the high scores, erases the
# flash, programs all banks and verifies them.
#
# The cartridge goes into the programmer's socket with its MIDI socket facing the inside of the
# programmer board and its bare back towards the board edge. The PIC must be programmed first,
# see flash-pic.sh.
#
# usage: ./flash-cart.sh [image]
exec "$(cd "$(dirname "$0")" && pwd)/Vide/flashrom.sh" "$@"
