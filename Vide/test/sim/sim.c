// Native simulation of the Vectrex parts the game uses: the BIOS functions of vectrex.h, the cartridge
// PIC with its EEPROM and bank switching, the functions of the assembler modules pic.s and music.s, and
// C versions of the assembler functions drawField (bloxorz.c) and Draw_VLpo (block.c).
//
// Instead of the analog hardware, the drawing functions follow the beam with the same data the real
// functions read, check it, and record the vectors of each frame, which can be saved as SVG. Sound is
// not simulated, the music data is not read.
#include "sim.h"
#include "vectrex.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t sim_mem[0x10000];
volatile uint16_t sim_VIA_t2;
volatile uint16_t sim_Vec_Rfrsh;

// inputs for the next Read_Btns and Joy_Digital, set by the test driver
uint8_t sim_buttons;
int8_t sim_joy_x;
int8_t sim_joy_y;

unsigned long sim_frames;
unsigned sim_errors;

// called by Wait_Recal at the start of each frame, in test.c
void test_frame(void);

void sim_error(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fprintf(stderr, "ERROR in frame %lu: ", sim_frames);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
    if (++sim_errors >= 20)
    {
        fprintf(stderr, "too many errors\n");
        exit(1);
    }
}

// ---------------------------------------------------------------------------
// vectors and texts of a frame, in units of the scale 0x7f, y up

#define MAX_SEGMENTS 2000
#define MAX_TEXTS 40

struct Segment
{
    float x0, y0, x1, y1;
    uint8_t intensity;
};

struct Text
{
    float x, y;
    char text[48];
};

struct Frame
{
    struct Segment segments[MAX_SEGMENTS];
    unsigned segmentCount;
    struct Text texts[MAX_TEXTS];
    unsigned textCount;
};

static struct Frame frames[2];
static struct Frame *frame = &frames[0];  // the frame being drawn
static struct Frame *shown = &frames[1];  // the last complete frame
static float beamX, beamY;
static uint8_t intensity;

static float scale(void)
{
    return dp_VIA_t1_cnt_lo / 127.0f;
}

static void beamTo(float x, float y, int draw)
{
    if (draw && frame->segmentCount < MAX_SEGMENTS)
    {
        struct Segment *s = &frame->segments[frame->segmentCount++];
        s->x0 = beamX;
        s->y0 = beamY;
        s->x1 = x;
        s->y1 = y;
        s->intensity = intensity;
    }
    beamX = x;
    beamY = y;
}

const char *sim_frame_texts(void)
{
    static char all[MAX_TEXTS * 50];
    all[0] = 0;
    for (unsigned i = 0; i < shown->textCount; i++)
    {
        strcat(all, i ? " | " : "");
        strcat(all, shown->texts[i].text);
    }
    return all;
}

// saves the last complete frame as SVG
void sim_save_svg(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f)
    {
        perror(path);
        return;
    }
    fprintf(f, "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"-160 -170 320 340\" width=\"480\" height=\"510\">\n"
               "<rect x=\"-160\" y=\"-170\" width=\"320\" height=\"340\" fill=\"black\"/>\n");
    for (unsigned i = 0; i < shown->segmentCount; i++)
    {
        struct Segment *s = &shown->segments[i];
        fprintf(f, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" stroke=\"#9cf\" stroke-opacity=\"%.2f\" "
                   "stroke-width=\"0.8\"/>\n",
                s->x0, -s->y0, s->x1, -s->y1, 0.3 + 0.7 * s->intensity / 127.0);
    }
    for (unsigned i = 0; i < shown->textCount; i++)
    {
        struct Text *t = &shown->texts[i];
        fprintf(f, "<text x=\"%.1f\" y=\"%.1f\" fill=\"#9cf\" font-family=\"monospace\" font-size=\"9\">", t->x, -t->y);
        for (const char *c = t->text; *c; c++)
        {
            if (*c == '<' || *c == '&')
                fprintf(f, "&#%d;", *c);
            else
                fputc(*c, f);
        }
        fprintf(f, "</text>\n");
    }
    fprintf(f, "</svg>\n");
    fclose(f);
}

// ---------------------------------------------------------------------------
// BIOS

void Wait_Recal(void)
{
    struct Frame *t = shown;
    shown = frame;
    frame = t;
    frame->segmentCount = 0;
    frame->textCount = 0;
    sim_frames++;
    beamX = beamY = 0;
    // the frame timer: the game reads the timeout flag of timer 2 only in musicTick, to play the music
    // notes of frames which took longer than 30,000 cycles, which are not simulated
    VIA_int_flags = 0;
    sim_VIA_t2 = sim_Vec_Rfrsh;
    test_frame();
}

void Reset0Ref(void)
{
    beamX = beamY = 0;
}

void Recalibrate(void)
{
    beamX = beamY = 0;
}

void Intensity_a(uint8_t a)
{
    intensity = a;
}

void Moveto_d(int8_t y, int8_t x)
{
    beamTo(beamX + x * scale(), beamY + y * scale(), 0);
}

// mode:y:x, mode 0 moves, 1 ends the list, others draw
void Draw_VL_mode(const void *list)
{
    const volatile int8_t *p = list;
    for (;; p += 3)
    {
        int8_t mode = p[0];
        if (mode == 1)
            break;
        beamTo(beamX + p[2] * scale(), beamY + p[1] * scale(), mode != 0);
    }
}

// pattern:y:x, pattern 0 moves, negative draws, positive ends the list
void Draw_VLp(const void *list)
{
    const volatile int8_t *p = list;
    for (; p[0] <= 0; p += 3)
    {
        beamTo(beamX + p[2] * scale(), beamY + p[1] * scale(), p[0] != 0);
    }
}

// a raster string, characters 0x20 to 0x6f of the BIOS font, ended by 0x80; returns the byte after it
static const uint8_t *printText(float x, float y, const uint8_t *s)
{
    struct Text *t = frame->textCount < MAX_TEXTS ? &frame->texts[frame->textCount++] : NULL;
    unsigned n = 0;
    for (; *s != 0x80; s++)
    {
        if (*s < 0x20 || *s > 0x6f)
            sim_error("text character 0x%02x outside of the BIOS font", *s);
        if (t && n < sizeof(t->text) - 1)
            t->text[n++] = (char)*s;
    }
    if (t)
    {
        t->text[n] = 0;
        t->x = x;
        t->y = y;
    }
    return s + 1;
}

void Print_Str_d(int8_t y, int8_t x, const void *text)
{
    printText(x, y, text);
}

// y:x:string:0x80, repeated until a y of 0 after a string
void Print_List(const void *list)
{
    const uint8_t *p = list;
    do
    {
        p = printText((int8_t)p[1], (int8_t)p[0], p + 2);
    } while (*p != 0);
}

void Read_Btns(void)
{
    Vec_Prev_Btns = Vec_Btn_State;
    Vec_Btn_State = sim_buttons;
    Vec_Buttons = (uint8_t)(sim_buttons & ~Vec_Prev_Btns);
}

// the axes enabled with Vec_Joy_Mux_1_X/Y, full deflection or 0
void Joy_Digital(void)
{
    Vec_Joy_1_X = Vec_Joy_Mux_1_X ? sim_joy_x : 0;
    Vec_Joy_1_Y = Vec_Joy_Mux_1_Y ? sim_joy_y : 0;
}

// a fixed sequence, for repeatable test runs
uint8_t Random(void)
{
    static uint32_t seed = 0x12345;
    seed = seed * 1103515245u + 12345u;
    return (uint8_t)(seed >> 16);
}

void Init_Music_chk(const void *music)
{
    (void)music;
}

void Do_Sound(void)
{
}

void DP_to_C8(void)
{
}

void DP_to_D0(void)
{
}

// ---------------------------------------------------------------------------
// the assembler functions of music.s and pic.s

void musicInit(void)
{
}

void musicPlay(void)
{
}

void psgWrite(uint8_t reg, uint8_t value)
{
    if (reg > 15)
        sim_error("psgWrite to register %u", reg);
    (void)value;
}

void delay10ms(void)
{
}

void startCartridge(uint8_t bank)
{
    sim_error("startCartridge(%u): starts another game", bank);
    exit(1);
}

// level data of both banks, with the symbols renamed by the Makefile, and the level data of the current
// bank, as the game sees it
struct Level;
extern const struct Level *const bank0_levels[], *const bank1_levels[];
extern const char *const bank0_solutions[], *const bank1_solutions[];
extern const uint8_t bank0_levelCount, bank1_levelCount;
extern const uint8_t bank0_levelOffset, bank1_levelOffset;
extern const uint8_t bank0_nextBank, bank1_nextBank;

#define BANK_LEVELS_MAX 18
const struct Level *levels[BANK_LEVELS_MAX];
const char *solutions[BANK_LEVELS_MAX];
uint8_t levelCount;
uint8_t levelOffset;
uint8_t nextBank;

static uint8_t bank = 0xff;

static void setBank(uint8_t b)
{
    const struct Level *const *l = b ? bank1_levels : bank0_levels;
    const char *const *s = b ? bank1_solutions : bank0_solutions;
    uint8_t count = b ? bank1_levelCount : bank0_levelCount;
    if (count > BANK_LEVELS_MAX)
    {
        fprintf(stderr, "bank %u has %u levels, BANK_LEVELS_MAX is %u\n", b, count, BANK_LEVELS_MAX);
        exit(1);
    }
    memset(levels, 0, sizeof(levels));
    memset(solutions, 0, sizeof(solutions));
    memcpy(levels, l, count * sizeof(*l));
    memcpy(solutions, s, count * sizeof(*s));
    levelCount = count;
    levelOffset = b ? bank1_levelOffset : bank0_levelOffset;
    nextBank = b ? bank1_nextBank : bank0_nextBank;
    bank = b;
}

uint8_t sim_bank(void)
{
    return bank;
}

// the PIC: commands of 5 bytes 'V', 'X', command, argument, check, each answered with a byte, like
// readCommand in mplabx/cartridge.X/main.c
static uint8_t eeprom[256];
static uint8_t eepromAddress;
static uint8_t command[5];
static unsigned commandLength;
static int reply = -1;
unsigned long sim_eeprom_writes;

void picWrite(uint8_t b)
{
    if (commandLength == 0 && reply >= 0)
        sim_error("PIC command sent before the reply of the last one was read");
    command[commandLength++] = b;
    if (commandLength < 5)
        return;
    commandLength = 0;
    uint8_t cmd = command[2], arg = command[3];
    if (command[0] != 'V' || command[1] != 'X' || command[4] != (cmd ^ arg ^ 0xa5))
    {
        sim_error("invalid PIC command %02x %02x %02x %02x %02x", command[0], command[1], cmd, arg, command[4]);
        return;
    }
    switch (cmd)
    {
    case 1: // CMD_VERSION
        reply = 5;
        break;
    case 2: // CMD_SET_EEPROM_ADR
        eepromAddress = arg;
        reply = arg;
        break;
    case 3: // CMD_EEPROM_WRITE
        eeprom[eepromAddress] = arg;
        sim_eeprom_writes++;
        reply = arg;
        break;
    case 4: // CMD_EEPROM_READ
        reply = eeprom[arg];
        break;
    case 5: // CMD_SET_BANK
        if (arg > 1)
        {
            sim_error("CMD_SET_BANK %u: not a Bloxorz bank", arg);
            exit(1);
        }
        setBank(arg);
        reply = arg;
        break;
    case 7: // CMD_UART_COUNT, no MIDI input
        reply = 0;
        break;
    case 10: // CMD_GET_BANK
        reply = bank;
        break;
    default:
        sim_error("PIC command %u not simulated", cmd);
        reply = 0;
        break;
    }
}

uint8_t picRead(void)
{
    if (reply < 0)
    {
        sim_error("picRead without a command");
        return 0;
    }
    uint8_t r = (uint8_t)reply;
    reply = -1;
    return r;
}

// CMD_UART_READ_BLOCK: no MIDI input
uint8_t picReadBlock(void)
{
    commandLength = 0;
    reply = -1;
    return 0;
}

// ---------------------------------------------------------------------------
// the assembler functions drawField and Draw_VLpo

extern int8_t lineYX_yx_s_dy_dx[];
extern uint8_t lineCount;
unsigned long sim_field_draws;
uint8_t sim_field_lines;  // lines of the last drawField

// Draws the line list of the level like drawField: 5 bytes per line, y, x, scale, dy, dx. A start of 0,0
// ends the list. A negative scale makes the start of the next line relative to the end of this line,
// with the scale of this line, instead of an absolute position.
void drawField(void)
{
    const volatile int8_t *e = lineYX_yx_s_dy_dx;
    int relative = 0;
    float moveScale = 1;
    unsigned n = 0;
    intensity = 0x35;
    for (;; e += 5, n++)
    {
        int8_t y = e[0], x = e[1];
        if (relative)
        {
            beamTo(beamX + x * moveScale, beamY + y * moveScale, 0);
        }
        else
        {
            if (y == 0 && x == 0)
                break;
            beamTo(x, y, 0);
        }
        int8_t s = e[2], dy = e[3], dx = e[4];
        float k = (s & 0x7f) / 127.0f;
        beamTo(beamX + dx * k, beamY + dy * k, 1);
        relative = s < 0;
        moveScale = k;
    }
    beamX = beamY = 0;
    if (n != lineCount)
        sim_error("drawField drew %u lines, the level has %u", n, lineCount);
    sim_field_lines = (uint8_t)n;
    sim_field_draws++;
}

// pattern:y:x like Draw_VLp, as the assembler in block.c reads it: two lines per loop, the end checked
// before the second line and after it. After the second line, the assembler loads the coordinates of
// the next entry before it checks for the end, so at an end there it also reads the 2 bytes after the
// end marker, from the ROM after the list, without using them. That read is left out here, else
// AddressSanitizer reports it for the animations with an even number of lines.
void Draw_VLpo(void *const list)
{
    const volatile int8_t *p = list;
    for (;;)
    {
        beamTo(beamX + p[2] * scale(), beamY + p[1] * scale(), p[0] != 0);
        p += 3;
        if (p[0] > 0)
            break;
        beamTo(beamX + p[2] * scale(), beamY + p[1] * scale(), p[0] != 0);
        p += 3;
        if (p[0] > 0)
            break;
    }
}
