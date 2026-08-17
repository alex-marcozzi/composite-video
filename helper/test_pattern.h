#ifndef TEST_PATTERN_160X120_H
#define TEST_PATTERN_160X120_H

#include <stdint.h>

#define TEST_PATTERN_WIDTH  160
#define TEST_PATTERN_HEIGHT 120

// Fills image_gray with 0-255 grayscale brightness values.
// Storage layout: image_gray[y * TEST_PATTERN_WIDTH + x]
static inline void fill_test_pattern_160x120(uint8_t *image_gray) {
    for (int y = 0; y < TEST_PATTERN_HEIGHT; y++) {
        for (int x = 0; x < TEST_PATTERN_WIDTH; x++) {
            uint8_t v = (uint8_t)((x * 255) / (TEST_PATTERN_WIDTH - 1));

            // Lower half: vertical grayscale bars.
            if (y >= TEST_PATTERN_HEIGHT / 2) {
                int bar = x / 20;
                switch (bar) {
                    case 0: v = 255; break;
                    case 1: v = 192; break;
                    case 2: v = 128; break;
                    case 3: v = 64;  break;
                    case 4: v = 0;   break;
                    case 5: v = 255; break;
                    case 6: v = 0;   break;
                    default: v = 128; break;
                }
            }

            // White outer border.
            if (x == 0 || y == 0 || x == TEST_PATTERN_WIDTH - 1 || y == TEST_PATTERN_HEIGHT - 1) {
                v = 255;
            }

            // Black inner border.
            if (x == 4 || y == 4 || x == TEST_PATTERN_WIDTH - 5 || y == TEST_PATTERN_HEIGHT - 5) {
                v = 0;
            }

            // Center crosshair.
            if (x == TEST_PATTERN_WIDTH / 2 || y == TEST_PATTERN_HEIGHT / 2) {
                v = 255;
            }

            // Center black square.
            if (x >= TEST_PATTERN_WIDTH / 2 - 5 && x <= TEST_PATTERN_WIDTH / 2 + 5 &&
                y >= TEST_PATTERN_HEIGHT / 2 - 5 && y <= TEST_PATTERN_HEIGHT / 2 + 5) {
                v = 0;
            }

            // Small white square inside center black square.
            if ((x == TEST_PATTERN_WIDTH / 2 - 3 || x == TEST_PATTERN_WIDTH / 2 + 3 ||
                 y == TEST_PATTERN_HEIGHT / 2 - 3 || y == TEST_PATTERN_HEIGHT / 2 + 3) &&
                x >= TEST_PATTERN_WIDTH / 2 - 3 && x <= TEST_PATTERN_WIDTH / 2 + 3 &&
                y >= TEST_PATTERN_HEIGHT / 2 - 3 && y <= TEST_PATTERN_HEIGHT / 2 + 3) {
                v = 255;
            }

            image_gray[y * TEST_PATTERN_WIDTH + x] = v;
        }
    }
}

#endif