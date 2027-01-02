#pragma once

#include <stdint.h>

void    user_matrix_cols_deselect_all(void);
void    user_matrix_col_select(uint8_t col);
void    user_matrix_col_deselect(uint8_t col);
uint8_t user_matrix_read_rows(void);

// optional, for a board that defines MATRIX_BOARD_SWEEP: sample every column in one go, leaving a column alone when its two reads differ
void user_matrix_sweep(__xdata uint8_t *pressed);
void user_matrix_scan_pre(void);
void user_matrix_scan_post(void);
void user_matrix_sinks_off(void);
