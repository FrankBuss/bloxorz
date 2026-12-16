// Included before each game source file of the native test build (gcc -include sim/sim.h).
//
// The game code is written for gcc6809 with -mint8, where int is 8 bit and long 16 bit, so its own
// stdint.h in ../source defines the 16 bit types with long. Natively these are the types of the system
// stdint.h, and the STDINT_H guard skips the game's stdint.h.
#ifndef SIM_H
#define SIM_H

#include <stdint.h>
#define STDINT_H

// the Vectrex address space, for the fixed addresses in the game code, which the Makefile rewrites
// from (type *)0xc81b to (type *)&sim_mem[0xc81b], and for the BIOS RAM variables in vectrex.h
extern uint8_t sim_mem[0x10000];

// The inline 6809 assembler is left out. drawField in bloxorz.c and Draw_VLpo in block.c consist only
// of assembler: the Makefile makes them weak symbols, and sim.c replaces them with C versions, which
// read the same data.
#define asm(...) ((void)0)

// inline functions of the Vectrex library headers, and of hardware.h
#define __INLINE static inline

#endif
