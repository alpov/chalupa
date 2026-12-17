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

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "main.h"
#include "TM1637Display.h"

#define TM1637_I2C_COMM1 0x40
#define TM1637_I2C_COMM2 0xC0
#define TM1637_I2C_COMM3 0x80

//
//      A
//     ---
//  F |   | B
//     -G-
//  E |   | C
//     ---
//      D
static const uint8_t digitToSegment[] = {
    // XGFEDCBA
    0b00111111, // 0
    0b00000110, // 1
    0b01011011, // 2
    0b01001111, // 3
    0b01100110, // 4
    0b01101101, // 5
    0b01111101, // 6
    0b00000111, // 7
    0b01111111, // 8
    0b01101111, // 9
    0b01110111, // A
    0b01111100, // b
    0b00111001, // C
    0b01011110, // d
    0b01111001, // E
    0b01110001  // F
};

/*
 * label segment encodings (XGFEDCBA)
 */

#define SEG_SPACE  0x00
#define SEG_O      0x3F
#define SEG_P      0x73
#define SEG_C      0x39
#define SEG_L      0x38
#define SEG_H      0x76
#define SEG_I      0x06
#define SEG_h      0x74
#define SEG_i      0x04
#define SEG_n      0x54
#define SEG_o      0x5C
#define SEG_E      0x79
#define SEG_t      0x78
#define SEG_u      0x1C

static const uint8_t kSegBlank[4] = { SEG_SPACE, SEG_SPACE, SEG_SPACE, SEG_SPACE };
static const uint8_t kSegInt[4]   = { SEG_I, SEG_n, SEG_t, SEG_SPACE };
static const uint8_t kSegTon[4]   = { SEG_t, SEG_SPACE, SEG_o, SEG_n };
static const uint8_t kSegTHi[4]   = { SEG_t, SEG_SPACE, SEG_H, SEG_i };
static const uint8_t kSegTPu[4]   = { SEG_t, SEG_SPACE, SEG_P, SEG_u };
static const uint8_t kSegHLo[4]   = { SEG_h, SEG_SPACE, SEG_L, SEG_o };
static const uint8_t kSegHEm[4]   = { SEG_h, SEG_SPACE, SEG_E, SEG_n };
static const uint8_t kSegOp[4]    = { SEG_O, SEG_P, SEG_SPACE, SEG_SPACE };
static const uint8_t kSegCl[4]    = { SEG_C, SEG_L, SEG_SPACE, SEG_SPACE };
static const uint8_t kSegOut[4]   = { SEG_O, SEG_u, SEG_t, SEG_SPACE };

static void bitDelay(void)
{
    // ~100us
	for (volatile uint32_t i = 0; i < 100; i++) {
    	;
    }
}

static void start(void)
{
	LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_OUTPUT);
    bitDelay();
}

static void stop(void)
{
	LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_OUTPUT);
    bitDelay();
    LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_INPUT);
    bitDelay();
    LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_INPUT);
    bitDelay();
}

static bool writeByte(uint8_t b)
{
    uint8_t data = b;

    // 8 Data Bits
    for (uint8_t i = 0; i < 8; i++) {
        // CLK low
        LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_OUTPUT);
        bitDelay();

        // Set data bit
        if (data & 0x01) {
        	LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_INPUT);
        } else {
        	LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_OUTPUT);
        }

        bitDelay();

        // CLK high
        LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_INPUT);
        bitDelay();
        data = data >> 1;
    }

    // Wait for acknowledge
    // CLK to zero
    LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_INPUT);
    bitDelay();

    // CLK to high
    LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_INPUT);
    bitDelay();
    uint8_t ack = LL_GPIO_IsInputPinSet(DISP_DIO_GPIO_Port, DISP_DIO_Pin);
    if (ack == 0) {
    	LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_OUTPUT);
    }

    bitDelay();
    LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_OUTPUT);
    bitDelay();

    return ack;
}

void TM1637_on(void)
{
    // Set the pin direction and default value.
    // Both pins are set as inputs, allowing the pull-up resistors to pull them up
    LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_INPUT);
    LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_INPUT);
    LL_GPIO_ResetOutputPin(DISP_CLK_GPIO_Port, DISP_CLK_Pin);
    LL_GPIO_ResetOutputPin(DISP_DIO_GPIO_Port, DISP_DIO_Pin);

    LL_GPIO_SetOutputPin(DISP_EN_GPIO_Port, DISP_EN_Pin);
    TM1637_showNumber(0);
}

void TM1637_off(void)
{
	LL_GPIO_ResetOutputPin(DISP_EN_GPIO_Port, DISP_EN_Pin);
    LL_GPIO_SetPinMode(DISP_CLK_GPIO_Port, DISP_CLK_Pin, LL_GPIO_MODE_ANALOG);
    LL_GPIO_SetPinMode(DISP_DIO_GPIO_Port, DISP_DIO_Pin, LL_GPIO_MODE_ANALOG);
}

static void sendSegments(const uint8_t *segs)
{
    // Write COMM1
    start();
    writeByte(TM1637_I2C_COMM1);
    stop();

    // Write COMM2 + first digit address
    start();
    writeByte(TM1637_I2C_COMM2 + 0x00);
    for (uint8_t k = 0; k < 4; k++) {
        // Write the data bytes
        writeByte(segs[k]);
    }
    stop();

    // Write COMM3 + brightness
    start();
    writeByte(TM1637_I2C_COMM3 + (TM1637_BRIGHTNESS & 0x7) + 0x08);
    stop();
}

void TM1637_showNumber(uint16_t num)
{
    uint8_t digits[4];

	for (int8_t i = 3; i >= 0; --i) {
		uint8_t digit = num % 10;
		digits[i] = (digit == 0 && num == 0 && i != 3) ? 0 : digitToSegment[digit & 0x0f];
		num /= 10;
	}

    sendSegments(digits);
}

void TM1637_showStr(tm1637_str_t str, uint8_t value)
{
    if (value > 0 && (str == TM1637_STR_OP || str == TM1637_STR_CL)) {
        uint8_t segs[4];
        segs[0] = (str == TM1637_STR_OP) ? SEG_O : SEG_C;
        segs[1] = (str == TM1637_STR_OP) ? SEG_P : SEG_L;
        segs[2] = (value >= 10) ? digitToSegment[value / 10] : SEG_SPACE;
        segs[3] = digitToSegment[value % 10];
        sendSegments(segs);
    } else {
        static const uint8_t * const table[] = {
            kSegBlank, kSegInt, kSegTon, kSegTHi, kSegTPu, kSegHLo, kSegHEm, kSegOp, kSegCl, kSegOut
        };
        sendSegments(table[str]);
    }
}
