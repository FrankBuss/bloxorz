#!/bin/bash
# Programs the cartridge PIC16F18323 over a PICkit 4 with mplabx/cartridge.X/flash.sh, by
# default the committed build/cartridge.hex.
#
# The cartridge must be on its own, not in the programmer or the Vectrex. Plug the PICkit onto
# J1 with its pin 1 on the square pad, and don't press the cartridge button. The high scores in
# the PIC's EEPROM are erased.
#
# usage: ./flash-pic.sh [hexfile]
# environment: IPE = the MPLAB IPE directory, default /opt/microchip/mplabx/v6.20/mplab_platform/mplab_ipe
exec "$(cd "$(dirname "$0")" && pwd)/mplabx/cartridge.X/flash.sh" "$@"
