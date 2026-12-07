/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef XELP_DEMO_BOARD_H
#define XELP_DEMO_BOARD_H

#ifdef __cplusplus
extern "C" {
#endif

/* The browser implements these the way a board implements its HAL. */
void board_putc(int byte);
void board_led(int red, int green, int blue, int interval_ms);
int board_adc(void);
void board_mode(int mode);

/* The browser initializes the console and delivers one byte at a time. */
void demo_reset(void);
void demo_input(int byte);

#ifdef __cplusplus
}
#endif

typedef struct {
    int rgb[3];
    int enabled;
    int interval_ms;
} DemoBoard;

static void update_led(const DemoBoard *board)
{
    board_led(board->rgb[0] * board->enabled, board->rgb[1] * board->enabled,
              board->rgb[2] * board->enabled, board->interval_ms * board->enabled);
}

static void reset_board(DemoBoard *board)
{
    board->rgb[0] = 64;
    board->rgb[1] = 192;
    board->rgb[2] = 255;
    board->enabled = 1;
    board->interval_ms = 0;
    update_led(board);
}

#endif
