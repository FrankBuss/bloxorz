// Test driver, called by Wait_Recal at the start of each frame: lets the logo, the credits and a demo run,
// then starts level 1 from the level select and plays all levels with the moves of the solutions file,
// one move per frame in which the game waits for input, through the simulated joystick and button 1.
// Checks that each move is taken, that the block never falls, and that each level ends with the next.
//
// environment:
//   BLOXORZ_SOLUTIONS  the moves, default solutions.txt: per level a line "level (count): moves", with
//                      the moves as arrows or U D L R, and * or 1 for button 1
//   BLOXORZ_SVG        a directory for SVG images of the screens: logo, credits, level select, and each
//                      level at its start
#include "sim.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// enum GameState_t of bloxorz.c, natively an unsigned int
enum
{
    Logo,
    Credits,
    LevelSelect,
    ClearMenu,
    GameSelect,
    MidiPlayer,
    BlockMovingToStart,
    BlockWaiting,
    BlockMoving,
    BlockFalling,
    BlockMovingAtEnd,
};
extern unsigned int gameState;
extern volatile uint8_t levelNumber;
extern uint8_t levelOffset;
extern uint8_t splitMode;
extern uint16_t moveCount;

extern uint8_t sim_buttons;
extern int8_t sim_joy_x, sim_joy_y;
extern unsigned long sim_frames, sim_field_draws, sim_eeprom_writes;
extern unsigned sim_errors;
extern uint8_t sim_field_lines;
void sim_error(const char *format, ...);
void sim_save_svg(const char *path);
const char *sim_frame_texts(void);

#define MAX_LEVELS 64
#define ATTRACT_FRAMES 2500
#define TIMEOUT_FRAMES 2000

static char *moves[MAX_LEVELS + 1]; // moves[level], U D L R 1
static int levelTotal;
static const char *svgDir;

static enum { Attract, Select, Play } phase = Attract;
static unsigned statesSeen;
static int level;              // the level played
static unsigned move;          // index of its next move
static int started;            // the level started, its number is checked
static int inputGiven;         // input in the last frame, released in this one
static unsigned long progress; // frame of the last progress, for the timeout
static unsigned levelFrames, minLines, maxLines;
static unsigned long totalMoves;
static unsigned swaps;          // button 1 presses of the level

static void fail(const char *format, ...)
{
    char msg[200];
    va_list args;
    va_start(args, format);
    vsnprintf(msg, sizeof(msg), format, args);
    va_end(args);
    sim_error("level %d, move %u: %s; texts on the screen: %s", level, move, msg, sim_frame_texts());
    exit(1);
}

static void svg(const char *name)
{
    if (!svgDir)
        return;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.svg", svgDir, name);
    sim_save_svg(path);
}

static void loadSolutions(void)
{
    const char *path = getenv("BLOXORZ_SOLUTIONS");
    if (!path)
        path = "solutions.txt";
    FILE *f = fopen(path, "r");
    if (!f)
    {
        perror(path);
        exit(1);
    }
    char line[2048];
    while (fgets(line, sizeof(line), f))
    {
        int n;
        char *p = strstr(line, "):");
        if (!p || sscanf(line, "%d", &n) != 1 || n < 1 || n > MAX_LEVELS)
            continue;
        char *m = malloc(strlen(p));
        size_t len = 0;
        for (p += 2; *p; p++)
        {
            // UTF-8 arrows: e2 86 90..93
            if ((uint8_t)p[0] == 0xe2 && (uint8_t)p[1] == 0x86 && (uint8_t)p[2] >= 0x90 && (uint8_t)p[2] <= 0x93)
            {
                m[len++] = "LURD"[(uint8_t)p[2] - 0x90];
                p += 2;
            }
            else if (strchr("UDLR1", *p))
                m[len++] = *p;
            else if (*p == '*')
                m[len++] = '1';
            else if (*p != ' ' && *p != '\n' && *p != '\r')
            {
                fprintf(stderr, "%s: level %d: unknown move '%c'\n", path, n, *p);
                exit(1);
            }
        }
        m[len] = 0;
        moves[n] = m;
        if (n > levelTotal)
            levelTotal = n;
    }
    fclose(f);
    for (int i = 1; i <= levelTotal; i++)
    {
        if (!moves[i])
        {
            fprintf(stderr, "%s: no moves for level %d\n", path, i);
            exit(1);
        }
    }
    printf("%d levels in %s\n", levelTotal, path);
}

// the level number the game shows
static int currentLevel(void)
{
    return levelOffset + levelNumber;
}

void test_frame(void)
{
    unsigned state = gameState;
    sim_buttons = 0;
    sim_joy_x = sim_joy_y = 0;

    if (sim_frames == 1)
    {
        setvbuf(stdout, NULL, _IOLBF, 0);
        svgDir = getenv("BLOXORZ_SVG");
        loadSolutions();
        progress = 1;
    }
    if (sim_frames - progress > TIMEOUT_FRAMES)
        fail("no progress for %d frames", TIMEOUT_FRAMES);

    switch (phase)
    {
    case Attract:
        // the logo, the credits pages and a demo, without input
        statesSeen |= 1u << state;
        progress = sim_frames;
        if (sim_frames == 100)
            svg("logo");
        if (sim_frames == 300)
            svg("credits1");
        if (sim_frames == 500)
            svg("credits2");
        if (sim_frames == ATTRACT_FRAMES)
        {
            if (!(statesSeen & (1u << Logo)) || !(statesSeen & (1u << Credits)) || !(statesSeen & (1u << BlockWaiting)))
                fail("attract mode without logo, credits or demo");
            printf("attract mode: logo, credits and demo in %d frames\n", ATTRACT_FRAMES);
            sim_buttons = 1; // any button ends the attract mode
            phase = Select;
            progress = sim_frames;
        }
        break;

    case Select:
        // button 1 starts the selected level 1, after the level select is shown for a while
        if (state == LevelSelect && sim_frames - progress == 30)
        {
            svg("select");
            sim_buttons = 1;
            phase = Play;
            level = 1;
            progress = sim_frames;
        }
        break;

    case Play:
        if (state == BlockFalling)
            fail("the block falls");
        if (inputGiven)
        {
            // the move of the last frame must be taken
            if (inputGiven == 2 && state == BlockWaiting)
                fail("the joystick move was not taken");
            inputGiven = 0;
            break;
        }
        if (state != BlockWaiting)
            break;
        if (!started)
        {
            if (currentLevel() != level)
                fail("level %d started instead", currentLevel());
            char name[16];
            snprintf(name, sizeof(name), "level%02d", level);
            svg(name);
            started = 1;
            move = 0;
            swaps = 0;
            levelFrames = (unsigned)sim_frames;
            minLines = maxLines = sim_field_lines;
            progress = sim_frames;
        }
        if (moves[level][move])
        {
            if (sim_field_lines < minLines)
                minLines = sim_field_lines;
            if (sim_field_lines > maxLines)
                maxLines = sim_field_lines;
            char m = moves[level][move++];
            if (m == '1')
            {
                if (!splitMode)
                    fail("button 1 without a split block");
                sim_buttons = 1;
                inputGiven = 1;
                swaps++;
            }
            else
            {
                sim_joy_x = m == 'L' ? -127 : m == 'R' ? 127 : 0;
                sim_joy_y = m == 'D' ? -127 : m == 'U' ? 127 : 0;
                inputGiven = 2;
            }
            progress = sim_frames;
            totalMoves++;
            break;
        }
        // all moves done, the game waits for input again: the next level must have started
        if (currentLevel() == level)
            fail("not solved after all moves");
        printf("level %2d: %3u moves, %u swaps, %4u frames, %3u to %3u lines\n", level, move - swaps, swaps,
               (unsigned)sim_frames - levelFrames, minLines, maxLines);
        if (level == levelTotal)
        {
            if (currentLevel() != 1)
                fail("after the last level, level 1 did not start, but level %d", currentLevel());
            printf("all %d levels solved with %lu moves, in %lu frames, %lu field drawings, %lu EEPROM writes, %u errors\n",
                   levelTotal, totalMoves, sim_frames, sim_field_draws, sim_eeprom_writes, sim_errors);
            exit(sim_errors ? 1 : 0);
        }
        level++;
        started = 0;
        // this frame is the first one of the next level, which waits for input
        test_frame();
        return;
    }
}
