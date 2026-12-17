// Author: avishorp@gmail.com
//
// This library is free software; you can redistribute it and/or
// modify it under the terms of the GNU Lesser General Public
// License as published by the Free Software Foundation; either
// version 2.1 of the License, or (at your option) any later version.
//
// This library is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
// Lesser General Public License for more details.
//
// You should have received a copy of the GNU Lesser General Public
// License along with this library; if not, write to the Free Software
// Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA

#ifndef __TM1637DISPLAY__
#define __TM1637DISPLAY__

#include <stdint.h>
#include <stdbool.h>

// A number from 0 (lowest brightness) to 7 (highest brightness)
#define TM1637_BRIGHTNESS 2

typedef enum {
    TM1637_STR_BLANK,
    TM1637_STR_INT,
    TM1637_STR_TON,
    TM1637_STR_THI,
    TM1637_STR_TPU,
    TM1637_STR_HLO,
    TM1637_STR_HEM,
    TM1637_STR_OP,
    TM1637_STR_CL,
    TM1637_STR_OUT,
} tm1637_str_t;

// TM1637 control
void TM1637_on(void);
void TM1637_off(void);

// Display a decimal number
void TM1637_showNumber(uint16_t num);

// Display a predefined string.
// For TM1637_STR_OP / TM1637_STR_CL: value > 0 appends a 2-digit countdown.
void TM1637_showStr(tm1637_str_t str, uint8_t value);

#endif // __TM1637DISPLAY__
