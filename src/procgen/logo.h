// LLM maintained
#pragma once
#include <stdint.h>

#define LOGO_COLS (6)
#define LOGO_ROWS (7)

// the sokol logo: a pixelated 'S', 0 is empty
static const uint32_t logo_pixels[LOGO_ROWS][LOGO_COLS] = {
    { 0, 0xFF7043, 0xFF7043, 0xFF7043, 0xFF7043, 0 },
    { 0xFFA726, 0xFFA726, 0, 0, 0xFFA726, 0xFFA726 },
    { 0xFFEE58, 0xFFEE58, 0, 0, 0, 0 },
    { 0, 0xD4E157, 0xD4E157, 0xD4E157, 0xD4E157, 0 },
    { 0, 0, 0, 0, 0x9CCC65, 0x9CCC65 },
    { 0x66BB6A, 0x66BB6A, 0, 0, 0x66BB6A, 0x66BB6A },
    { 0, 0x42A5F5, 0x42A5F5, 0x42A5F5, 0x42A5F5, 0 },
};
