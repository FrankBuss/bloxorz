// Native replacement for vectrex.h of the Vide C library: the BIOS functions the game uses, implemented
// in sim.c, and the BIOS RAM variables and VIA registers at their Vectrex addresses in sim_mem, like the
// fixed addresses in bloxorz.c (pot0 is Vec_Joy_1_X, t1lolc is dp_VIA_t1_cnt_lo).
#ifndef SIM_VECTREX_H
#define SIM_VECTREX_H

#include <stdint.h>

extern uint8_t sim_mem[0x10000];

#define SIM_U8(a) (*(volatile uint8_t *)&sim_mem[a])
#define SIM_S8(a) (*(volatile int8_t *)&sim_mem[a])

#define Vec_Btn_State SIM_U8(0xc80f)  // buttons pressed now
#define Vec_Prev_Btns SIM_U8(0xc810)  // buttons pressed at the last Read_Btns
#define Vec_Buttons SIM_U8(0xc811)    // buttons pressed since the last Read_Btns
#define Vec_Joy_1_X SIM_S8(0xc81b)
#define Vec_Joy_1_Y SIM_S8(0xc81c)
#define Vec_Joy_Mux_1_X SIM_U8(0xc81f)
#define Vec_Joy_Mux_1_Y SIM_U8(0xc820)
#define Vec_Text_Width SIM_S8(0xc82b)
#define dp_VIA_t1_cnt_lo SIM_U8(0xd004)
#define VIA_t2_hi SIM_U8(0xd009)
#define VIA_int_flags SIM_U8(0xd00d)

// 16 bit, as separate variables, Vec_Rfrsh is at an odd address
extern volatile uint16_t sim_VIA_t2;
extern volatile uint16_t sim_Vec_Rfrsh;
#define VIA_t2 sim_VIA_t2
#define Vec_Rfrsh sim_Vec_Rfrsh

void Wait_Recal(void);
void Reset0Ref(void);
void Recalibrate(void);
void Intensity_a(uint8_t a);
void Moveto_d(int8_t y, int8_t x);
void Draw_VL_mode(const void *list);
void Draw_VLp(const void *list);
void Print_Str_d(int8_t y, int8_t x, const void *text);
void Print_List(const void *list);
void Read_Btns(void);
void Joy_Digital(void);
uint8_t Random(void);
void Init_Music_chk(const void *music);
void Do_Sound(void);
void DP_to_C8(void);
void DP_to_D0(void);

#endif
