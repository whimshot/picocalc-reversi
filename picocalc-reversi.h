
#ifndef PICOCALC_REVERSI_H
#define PICOCALC_REVERSI_H

/* ─── Includes ────────────────────────────────────────────────────────── */

#include <stdbool.h>

#include "graphic-game-board.h"

/* ─── Constants / Macros ──────────────────────────────────────────────── */

const int top_left_row = 5;
const int top_left_col = 5;
const int cell_width = 4;
const int cell_height = 2;

/* ─── Function Prototypes ─────────────────────────────────────────────── */

// needed by keyboard.c in drivers
// volatile bool user_interrupt = false;

#define COLOR_TEXT RGB565(224, 224, 224)

extern int screenshot_filenum;

int black_score, white_score;
bool game_started;
bool game_over;
bool move_selected;

void shell_exit(void);
bool in_bounds(int r, int c);
int evaluate_move(int r, int c, char piece, bool apply);
bool has_valid_moves(char piece);
void count_pieces(int *human_score, int *machine_score);
void machine_turn(void);

#endif /* PICOCALC_REVERSI_H */
