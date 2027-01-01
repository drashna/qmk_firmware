/*
Copyright 2012 Jun Wako <wakojun@gmail.com>
Copyright 2013 Oleg Kostyuk <cub.uanic@gmail.com>
Copyright 2015 ZSA Technology Labs Inc (@zsa)
Copyright 2020 Christopher Courtney <drashna@live.com> (@drashna)

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 * scan matrix
 */
#include <stdint.h>
#include <stdbool.h>
#include <avr/io.h>
#include "wait.h"
#include "action_layer.h"
#include "print.h"
#include "debug.h"
#include "util.h"
#include "matrix.h"
#include "debounce.h"
#include "ergodox_ez.h"

/*
 * This constant define not debouncing time in msecs, assuming eager_pr.
 *
 * On Ergodox matrix scan rate is relatively low, because of slow I2C.
 * Now it's only 317 scans/second, or about 3.15 msec/scan.
 * According to Cherry specs, debouncing time is 5 msec.
 *
 * However, some switches seem to have higher debouncing requirements, or
 * something else might be wrong. (Also, the scan speed has improved since
 * that comment was written.)
 */

/* matrix state(1:on, 0:off) */
extern matrix_row_t matrix[MATRIX_ROWS];     // debounced values
extern matrix_row_t raw_matrix[MATRIX_ROWS]; // raw values

static void init_cols(void);
static void unselect_rows(void);

#define ALL_ROWS ((1 << MATRIX_ROWS_PER_SIDE) - 1)
#define RIGHT_DRAIN_TIMEOUT_US 30

static const pin_t right_row_pins[MATRIX_ROWS_PER_SIDE] = {B0, B1, B2, B3, D2, D3, C6};

static uint8_t mcp23018_reset_loop;
// last value written to the left hand rows, 0 is never written so it forces a write
static uint8_t mcp23018_outputs;

void matrix_init_custom(void) {
    // initialize row and col

    mcp23018_status  = init_mcp23018();
    mcp23018_outputs = 0;

    unselect_rows();
    init_cols();
}

static matrix_row_t read_right_cols(void) {
    /* read from teensy
     * bitmask is 0b11110011, but we want those all
     * in the lower six bits.
     */
    return 0x3F & ~((PINF & 0x03) | ((PINF & 0xF0) >> 2));
}

// Selects rows on the right hand and reads the columns
static matrix_row_t read_right_rows(uint8_t rows) {
    // Output low(DDR:1, PORT:0) to select
    for (uint8_t row = 0; row < MATRIX_ROWS_PER_SIDE; row++) {
        if (rows & (1 << row)) {
            gpio_set_pin_output(right_row_pins[row]);
            gpio_write_pin_low(right_row_pins[row]);
        }
    }
    matrix_output_select_delay();
    matrix_row_t data = read_right_cols();
    unselect_rows();
    // the pull-ups are slow to charge the columns, so wait until they have
    for (uint8_t i = 0; i < RIGHT_DRAIN_TIMEOUT_US && read_right_cols(); i++) {
        wait_us(1);
    }
    return data;
}

// Selects rows on the left hand and reads the columns
static matrix_row_t read_left_rows(uint8_t rows) {
    if (mcp23018_status) { // if there was an error
        return 0;
    }

    // set active rows low : 0
    // set other rows hi-Z : 1
    uint8_t outputs = 0xFF & ~rows;
    uint8_t data    = 0;
    if (outputs != mcp23018_outputs) {
        mcp23018_status = i2c_write_register(I2C_ADDR, GPIOA, &outputs, 1, ERGODOX_EZ_I2C_TIMEOUT);
        if (!mcp23018_status) {
            mcp23018_outputs = outputs;
            // reading GPIOB (column port) since in mcp23018's sequential mode
            // it is addressed directly after writing to GPIOA
            mcp23018_status = i2c_receive(I2C_ADDR, &data, 1, ERGODOX_EZ_I2C_TIMEOUT);
        }
    } else {
        // the rows are already selected, so only GPIOB needs to be addressed
        mcp23018_status = i2c_read_register(I2C_ADDR, GPIOB, &data, 1, ERGODOX_EZ_I2C_TIMEOUT);
    }
    return mcp23018_status ? 0 : 0x3F & ~data;
}

// Reading row by row is slow, so this reads all rows without a pressed key at
// once, and only goes through them one by one if that finds a key.
static bool scan_hand(matrix_row_t hand[], matrix_row_t (*read_rows)(uint8_t rows)) {
    uint8_t rows = 0;
    for (uint8_t row = 0; row < MATRIX_ROWS_PER_SIDE; row++) {
        if (hand[row]) {
            rows |= 1 << row;
        }
    }
    if (read_rows(ALL_ROWS & ~rows)) {
        rows = ALL_ROWS;
    }

    bool changed = false;
    for (uint8_t row = 0; row < MATRIX_ROWS_PER_SIDE; row++) {
        if (rows & (1 << row)) {
            matrix_row_t data = read_rows(1 << row);
            if (hand[row] != data) {
                hand[row] = data;
                changed   = true;
            }
        }
    }
    return changed;
}

bool matrix_scan_custom(matrix_row_t current_matrix[]) {
    if (mcp23018_status) { // if there was an error
        if (++mcp23018_reset_loop == 0) {
            print("trying to reset mcp23018\n");
            mcp23018_status  = init_mcp23018();
            mcp23018_outputs = 0;
            if (mcp23018_status) {
                print("left side not responding\n");
            } else {
                print("left side attached\n");
                ergodox_blink_all_leds();
#ifdef RGB_MATRIX_ENABLE
                rgb_matrix_init(); // re-init driver on reconnect
#endif
            }
        }
    }

#ifdef LEFT_LEDS
    mcp23018_status = ergodox_left_leds_update();
    // updating the LEDs overwrites the row outputs
    mcp23018_outputs = 0;
#endif // LEFT_LEDS
    bool changed = scan_hand(current_matrix, read_left_rows);
    changed |= scan_hand(current_matrix + MATRIX_ROWS_PER_SIDE, read_right_rows);

    return changed;
}

/* Column pin configuration
 *
 * Teensy
 * col: 0   1   2   3   4   5
 * pin: F0  F1  F4  F5  F6  F7
 *
 * MCP23018
 * col: 0   1   2   3   4   5
 * pin: B5  B4  B3  B2  B1  B0
 */
static void init_cols(void) {
    // init on mcp23018
    // not needed, already done as part of init_mcp23018()

    // init on teensy
    gpio_set_pin_input_high(F0);
    gpio_set_pin_input_high(F1);
    gpio_set_pin_input_high(F4);
    gpio_set_pin_input_high(F5);
    gpio_set_pin_input_high(F6);
    gpio_set_pin_input_high(F7);
}

/* Row pin configuration
 *
 * Teensy
 * row: 7   8   9   10  11  12  13
 * pin: B0  B1  B2  B3  D2  D3  C6
 *
 * MCP23018
 * row: 0   1   2   3   4   5   6
 * pin: A0  A1  A2  A3  A4  A5  A6
 */
static void unselect_rows(void) {
    // no need to unselect on mcp23018, because the select step sets all
    // the other row bits high, and it's not changing to a different
    // direction

    // unselect on teensy
    gpio_set_pin_input(B0);
    gpio_set_pin_input(B1);
    gpio_set_pin_input(B2);
    gpio_set_pin_input(B3);
    gpio_set_pin_input(D2);
    gpio_set_pin_input(D3);
    gpio_set_pin_input(C6);
}

// DO NOT REMOVE
// Needed for proper wake/sleep
void matrix_power_up(void) {
    mcp23018_status  = init_mcp23018();
    mcp23018_outputs = 0;

    unselect_rows();
    init_cols();

    // initialize matrix state: all keys off
    for (uint8_t i = 0; i < MATRIX_ROWS; i++) {
        matrix[i] = 0;
    }
}
