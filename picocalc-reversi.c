/*
    picocalc-reversi.c
    
    Reversi (Othello) for the ClockworkPi PicoCalc handheld.
    
    Gameplay overview:
        - The human plays BLACK and moves first; 
            the built-in "machine" plays WHITE.
        - Arrow keys move a selector around the 8x8 board, 
            ENTER places a disc.
        - If a side has no legal move it passes; when neither side can move the
            game ends and the higher disc count wins.
    
    Function keys:
    F1  Quit back to the PicoCalc shell (RP2350 only).
        At the moment there is not an equivalent 
        way to exit on non-RP2350 boards, so you have to
        power-cycle to get back to the shell.        
    F2  Start a new game, resetting the board and scores.
        This works mid-game as well, so you can restart
        if you get stuck or want to try a different strategy.
    F4  Screenshot (RP2350 only) so you can share your high
        score with friends.
    F5  Reboot into BOOTSEL (USB mass-storage firmware loader)
        mode. This is the same as holding the BOOTSEL button
        while powering on.  This is done to aid in development
        and testing, and is not a feature of the original game.
    
    Board state, the board type constants (REVERSI), EMPTY/WHITE/BLACK, the disc
    sprites, selector helpers and the global game flags (game_started,
    move_selected, game_over, selector_r/c, black_score, white_score) are
    declared in picocalc-reversi.h and graphic-game-board.h.
 */

#include <stdio.h>
#include <string.h>

#include "pico/bootrom.h"

#include "picocalc-reversi.h"
#include "external/picocalc-gameboard/gameboard.h"
#include "external/picocalc-gameboard/colors.h"
#include "external/picocalc-gameboard/reversiboard.h"
#include "external/picocalc-gameboard/checkerboard.h"
#include "external/picocalc-gameboard/battleshipboard.h"

// Screenshot support is only available on RP2350 builds.
#if PICO_RP2350
#include "lcdshot.h"
#endif

// RGB565 colors used for the on-screen key legend and default text.
#define GREY RGB565(128, 128, 128)
#define KEY_COLOR RGB565(0, 224, 224)
#define DEFAULT_COLOR RGB565(255, 255, 255)

/*
    The eight compass directions, as (row, column) deltas. Index d in dr[] and
    dc[] together describe one direction: NW, N, NE, W, E, SW, S, SE.
*/
const int dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
const int dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

// Scratch buffer for formatted score text (currently unused in this file).
char score[128];
const int SCORE_WIDTH = 20;
/*
    Leave the game and return to the PicoCalc shell.
    Only possible on RP2350 boards that were launched from the shell via the
    UF2 Loader; otherwise an explanatory message is printed instead.
 */
void shell_exit()
{
#if PICO_RP2350
    // Files must be closed first; the REPL keeps none open between commands
    printf("Returning to the shell...\n");
    if (!picocalc_shell_exit())
    {
        // It only returns when there is no shell to go back to
        printf("Cannot return to the shell.\n");
        printf("The shell needs UF2 Loader to have\nstarted this program, and the\nshell on the SD card.\n");
    }
#else
    printf("The PicoCalc shell needs an RP2350.\n");
#endif
}

// Returns true if (r, c) lies on the board.
bool in_bounds(int r, int c)
{
    return r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE;
}

/*
    Returns number of pieces flipped if 'piece' is placed at (r, c).
    If 'apply' is true, modifies the board.

    How it works: from (r, c), walk outward in each of the 8 directions over a
    run of opponent discs. If that run is non-empty and ends on one of our own
    discs, the whole run is sandwiched and would be flipped. The square must be
    empty and on the board, and at least one direction must flip something for
    the move to be legal.

    When 'apply' is true and the move is legal, this function also places the
    disc, redraws the board and updates the score line at the top of the screen.
*/
int evaluate_move(int r, int c, char piece, bool apply)
{
    // Occupied or off-board squares are never legal.
    if (!in_bounds(r, c) || board[r][c] != EMPTY)
        return 0;
    char opponent = (piece == WHITE) ? BLACK : WHITE;
    int total_flipped = 0;
    // Scan all eight directions from the candidate square.
    for (int d = 0; d < 8; d++)
    {
        int nr = r + dr[d];
        int nc = c + dc[d];
        int count = 0;
        // Skip over a contiguous run of opponent discs, counting them.
        while (in_bounds(nr, nc) && board[nr][nc] == opponent)
        {
            nr += dr[d];
            nc += dc[d];
            count++;
        }
        // The run only counts if it is bracketed by one of our own discs.
        if (count > 0 && in_bounds(nr, nc) && board[nr][nc] == piece)
        {
            total_flipped += count;
            if (apply)
            {
                // Flip the run. Every square in it is already known to be on the board.
                int fr = r + dr[d];
                int fc = c + dc[d];
                for (int i = 0; i < count; i++)
                {
                    board[fr][fc] = piece;
                    fr += dr[d];
                    fc += dc[d];
                }
            }
        }
    }
    // A real move: place the new disc, then refresh the display and scores.
    if (apply && total_flipped > 0)
    {
        board[r][c] = piece;
        place_piece((piece == WHITE) ? &white_disc : &black_disc, r, c);
        redraw_board(&board);
        count_pieces(&black_score, &white_score);
        // "\033[H" moves the terminal cursor to the home position (top-left).
        lcd_erase_line(0, 0, SCORE_WIDTH); // Clear the score line before printing the scores
        sprintf(score, "White: %d Black: %d", white_score, black_score);
        lcd_putstr(0, 0, score);
    }
    return total_flipped;
}

// Returns true if 'piece' has at least one legal move anywhere on the board.
// Used to decide whether a side must pass or whether the game is over.
bool has_valid_moves(char piece)
{
    for (int r = 0; r < BOARD_SIZE; r++)
    {
        for (int c = 0; c < BOARD_SIZE; c++)
        {
            // apply == false, so this only tests legality without changing the board.
            if (evaluate_move(r, c, piece, false) > 0)
                return true;
        }
    }
    return false;
}

// Counts the discs of each color on the board and stores the totals through
// the supplied pointers.
void count_pieces(int *black_score, int *white_score)
{
    *black_score = 0;
    *white_score = 0;
    for (int r = 0; r < BOARD_SIZE; r++)
    {
        for (int c = 0; c < BOARD_SIZE; c++)
        {
            if (board[r][c] == BLACK)
                (*black_score)++;
            else if (board[r][c] == WHITE)
                (*white_score)++;
        }
    }
}

/*
    Simple MACHINE prioritizing corners, then maximum flips

    Greedy one-ply algorithm for WHITE: every legal move is scored as its flip count,
    plus a +20 bonus for the four corners (which can never be flipped back).
    The highest-scoring move is played; ties keep the first one found
    (row-major order).
*/
void machine_turn(void)
{
    int best_r = -1, best_c = -1, best_score = -1;
    for (int r = 0; r < BOARD_SIZE; r++)
    {
        for (int c = 0; c < BOARD_SIZE; c++)
        {
            int flips = evaluate_move(r, c, WHITE, false);
            if (flips > 0)
            {
                int weight = flips;
                // Bonus weight for capturing corners
                if ((r == 0 || r == 7) && (c == 0 || c == 7))
                    weight += 20;
                if (weight > best_score)
                {
                    best_score = weight;
                    best_r = r;
                    best_c = c;
                }
            }
        }
    }
    // best_r stays -1 when WHITE has no legal move, in which case it passes.
    if (best_r != -1)
    {
        evaluate_move(best_r, best_c, WHITE, true);
    }
}

/*
    Draws the text surrounding the game board, including the function-key legend.

    Draws the function-key legend down the sides of the screen. Each label is
    written vertically, one character per row. The first three characters (the
    key name, e.g. "F1 ") are drawn in KEY_COLOR and the rest in grey. If a
    label won't fit in the remaining rows of the current column, drawing wraps
    to the right-hand column.
*/
void sidebars(void)
{
    int start_row = 2;
    int left_column = 0;
    int right_column = 39;
    lcd_erase_line(0, 0, 39); // Clear top row for title
    char title[32];
    snprintf(title, sizeof(title), "Reversi (v%s)", PICO_PROGRAM_VERSION_STRING);
    int title_column = 40 - strlen(title); // right-align the title
    lcd_set_underscore(true);
    lcd_putstr(title_column, 0, title);
    lcd_set_underscore(false);
    lcd_putstr(0, 31, "Select a square and press ENTER");
#if PICO_RP2350
    const char *menu_items[] = {
        "F1 Quit",
        "F2 New Game",
        "F4 Screenshot",
        "F5 BOOTSEL"};
#else
    // Quit and Screenshot are RP2350-only, so they are omitted here.
    const char *menu_items[] = {
        "F2 New Game",
        "F5 BOOTSEL"};
#endif
    const int MENU_COUNT = sizeof(menu_items) / sizeof(menu_items[0]);
    int row = start_row;
    int column = left_column;
    for (int menu_item = 0; menu_item < MENU_COUNT; menu_item++)
    {
        char item[16];
        strcpy(item, menu_items[menu_item]);
        // Switch to the right-hand column if this label won't fit below.
        int remaining_rows = 32 - row;
        if (remaining_rows < strlen(item))
        {
            column = right_column;
            row = start_row;
        }
        // Draw the label vertically, one character per row.
        for (int i = 0; i < strlen(item); i++)
        {
            if (i < 3)
                lcd_set_foreground(KEY_COLOR);
            else
                lcd_set_foreground(GREY);
            lcd_putc(column, row, item[i]);
            row++;
        }
        // Blank row between labels.
        row++;
    }
    lcd_set_foreground(DEFAULT_COLOR);
}

/*
    Resets all state for a fresh game and redraws the board.
    main() currently repeats this logic inline for F2 instead
    of calling it because reasons.
*/
void restart_game(int board_type)
{
    move_selected = false;
    game_started = false;
    init_board(&board, board_type);
    count_pieces(&black_score, &white_score);
    render_board(&board);
    lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
    lcd_putstr(0, 31, "Select a square and press ENTER");
}

int main(void)
{
    picocalc_init(); // Initialize PicoCalc hardware and drivers
    stdio_init_all();
    int board_type = REVERSI;
    init_board(&board, board_type); // Initialize the Reversi board with starting pieces
    lcd_enable_cursor(false);       // Turn cursor off
    lcd_set_foreground(COLOR_TEXT);
    lcd_set_bold(true);
    sb_write_lcd_backlight(255);      // Set the LCD backlight to maximum brightness
    sb_write_keyboard_backlight(255); // Set the keyboard backlight to maximum brightness
    // Display initial instructions and prompt for user input
    game_started = false; // the game hasn't started yet
    move_selected = false;
    bool running = true;
    render_board(&board);
    sidebars();
/*
    Main game loop. Each pass is one round: the human (BLACK) picks a move,
    then the machine (WHITE) replies.
*/
    while (running)
    {
        // Work out who can move this round; this drives passing and game over.
        bool black_can_move = has_valid_moves(BLACK);
        bool white_can_move = has_valid_moves(WHITE);
        // both sides are out of moves the game is over.
        if (!black_can_move && !white_can_move)
        {
            // Check for end of game conditions. Outcome.
            count_pieces(&black_score, &white_score);
            if (black_score > white_score) // Black wins.
            {
                redraw_board(&board);
                lcd_erase_line(0, 0, 39); // Clear the score line before printing the scores
                sprintf(score, "White: %d Black: %d. Black Wins!", white_score, black_score);
                lcd_putstr(0, 0, score);
                lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
                lcd_putstr(0, 31, "GAME OVER!");
                erase_selector(GAMEBOARD_GREEN);
                game_over = true;
            }
            else if (white_score > black_score) // White wins.
            {
                redraw_board(&board);
                lcd_erase_line(0, 0, 39); // Clear the score line before printing the scores
                sprintf(score, "White: %d Black: %d. White Wins!", white_score, black_score);
                lcd_putstr(0, 0, score);
                lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
                lcd_putstr(0, 31, "GAME OVER!");
                erase_selector(GAMEBOARD_GREEN);
                game_over = true;
            }
            else // The game is a tie.
            {
                redraw_board(&board);
                lcd_erase_line(0, 0, 39); // Clear the score line before printing the scores
                sprintf(score, "White: %d Black: %d. It's A TIE!", white_score, black_score);
                lcd_putstr(0, 0, score);
                lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
                lcd_putstr(0, 31, "GAME OVER!");
                erase_selector(GAMEBOARD_GREEN);
                game_over = true;
            }
            // After game over, only the function keys do anything.
            uint8_t key = (uint8_t)keyboard_get_key(); // Get next key pressed
            switch (key)
            {
            case KEY_F2:
                // New game: reset flags and board, then redraw everything.
                move_selected = false;
                game_started = false;
                init_board(&board, board_type);
                count_pieces(&black_score, &white_score);
                render_board(&board);
                sidebars();
                lcd_erase_line(0, 0, SCORE_WIDTH); // Clear the score line before printing the scores
                sprintf(score, "White: %d Black: %d", white_score, black_score);
                lcd_putstr(0, 0, score);
                lcd_erase_line(31, 0, 39); // Clear the status line
                lcd_putstr(0, 31, "Select a square and press ENTER");
                break;
            case KEY_F5:
                // Reboot into the BOOTSEL USB bootloader.
                reset_usb_boot(0, 0);
                break;
#if PICO_RP2350 // functions that only work on RP2350 based boards
            case KEY_F1:
                running = false;
                shell_exit(); // Exit the shell cleanly
                break;
            case KEY_F4:
                char saved[80];
                lcd_screenshot(PICO_PROGRAM_NAME, saved, sizeof saved);
                break;
#endif
            }
        }
        // ---- Human turn (BLACK) ----
        if (black_can_move)
        {
            redraw_board(&board);
            count_pieces(&black_score, &white_score);
            lcd_erase_line(0, 0, SCORE_WIDTH); // Clear the score line before printing the scores
            sprintf(score, "White: %d Black: %d", white_score, black_score);
            lcd_putstr(0, 0, score);
            move_selector(selector_r, selector_c); // Place cursor at the current position
            move_selected = false;
            // Keep reading keys until the player confirms a square (or quits).
            while (!move_selected)
            {
                uint8_t key = (uint8_t)keyboard_get_key(); // Get next key pressed
                switch (key)
                {
                // Arrow keys move the selector, clamped to the board edges.
                case KEY_UP:
                    if (selector_r > 0)
                    {
                        move_selector(selector_r - 1, selector_c);
                    }
                    break;
                case KEY_DOWN:
                    if (selector_r < BOARD_SIZE - 1)
                    {
                        move_selector(selector_r + 1, selector_c);
                    }
                    break;
                case KEY_RIGHT:
                    if (selector_c < BOARD_SIZE - 1)
                    {
                        move_selector(selector_r, selector_c + 1);
                    }
                    break;
                case KEY_LEFT:
                    if (selector_c > 0)
                    {
                        move_selector(selector_r, selector_c - 1);
                    }
                    break;
                // ENTER confirms the move; the first ENTER also starts the game.
                case KEY_RETURN:
                case KEY_ENTER:
                    move_selected = true; // Set move_selected to true to exit the loop
                    if (!game_started)
                        game_started = true;
                    break;
#if PICO_RP2350 // functions that only work on RP2350 based boards
                case KEY_F1:
                    running = false;
                    move_selected = true; // close the !move_selected while loop
                    lcd_reset();
                    shell_exit(); // Exit the shell cleanly
                    break;
                case KEY_F4:
                    char saved[80];
                    lcd_screenshot(PICO_PROGRAM_NAME, saved, sizeof saved);
                    break;
#endif
                case KEY_F2:
                    // New game mid-turn. move_selected stays false so the
                    // key-reading loop keeps going on the fresh board.
                    move_selected = false;
                    game_started = false;
                    init_board(&board, board_type);
                    count_pieces(&black_score, &white_score);
                    render_board(&board);
                    lcd_erase_line(0, 0, SCORE_WIDTH); // Clear the score line before printing the scores
                    sprintf(score, "White: %d Black: %d", white_score, black_score);
                    lcd_putstr(0, 0, score);
                    lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
                    lcd_putstr(0, 31, "Select a square and press ENTER");
                    break;
                case KEY_F5:
                    reset_usb_boot(0, 0);
                    break;
                default:
                    break;
                }
            }
            // Try to play the selected square. A return of 0 means it flips
            // nothing, i.e. an illegal move, so ask again from the top of the loop.
            if (game_started)
            {
                if (evaluate_move(selector_r, selector_c, BLACK, true) == 0)
                {
                    lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
                    lcd_putstr(0, 31, "Invalid move. Try again:");
                    continue;
                }
            }
        }
        // BLACK has no legal move: just refresh the display (WHITE moves below).
        else if (game_started)
        {
            redraw_board(&board);
            count_pieces(&black_score, &white_score);
            lcd_erase_line(0, 0, SCORE_WIDTH); // Clear the score line before printing the scores
            sprintf(score, "White: %d Black: %d", white_score, black_score);
            lcd_putstr(0, 0, score);
        }
        // ---- Machine turn (WHITE) ----
        if (has_valid_moves(WHITE) && game_started)
        {
            // Clear the selector highlight and settle BLACK's disc before WHITE replies.
            erase_selector(GAMEBOARD_GREEN);
            place_piece(&black_disc, selector_r, selector_c);
            redraw_board(&board);
            count_pieces(&black_score, &white_score);
            lcd_erase_line(0, 0, SCORE_WIDTH); // Clear the score line before printing the scores
            sprintf(score, "White: %d Black: %d", white_score, black_score);
            lcd_putstr(0, 0, score);
            machine_turn();
            lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
            lcd_putstr(0, 31, "White has moved. Your turn.");
        }
        // WHITE is stuck but BLACK still has moves: announce the pass.
        else if (has_valid_moves(BLACK) && game_started)
        {
            lcd_erase_line(31, 0, 39); // Clear the status line before printing the error
            lcd_putstr(0, 31, "White had no moves and passed!");
        }
    }
    return 0;
}