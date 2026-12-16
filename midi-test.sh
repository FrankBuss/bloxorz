#!/bin/bash
# Plays a song on the Vectrex's MIDI player with music/play.sh, by default "The [BITCRUSHER]"
# by A64, 162 s; "title" plays the Bloxorz title music, 187 s. Mutes at the end, also after
# Ctrl+C.
#
# The MIDI out of a USB MIDI interface on the PC goes into the cartridge's DIN socket. On the
# Vectrex, button 4 in the level select starts the MIDI player.
#
# usage: ./midi-test.sh [bitcrusher|title] [--loop]
# environment: MIDI = the raw MIDI device, default the first /dev/snd/midiC*D*
song=bitcrusher
case "$1" in bitcrusher|title) song="$1"; shift ;; esac
exec "$(cd "$(dirname "$0")" && pwd)/music/play.sh" "$song" "$@"
