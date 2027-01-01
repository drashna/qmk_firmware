// Copyright 2026 QMK
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "test_common.hpp"

extern "C" {
#include "wpm.h"

void set_time(uint32_t t);
void advance_time(uint32_t ms);
}

class WpmFixture : public TestFixture {
   public:
    WpmFixture() {
        // wpm.c keeps its timers and sample buffer between tests, so time must not
        // go backwards, and every sample period has to be rotated out.
        static uint32_t start_time = 0;
        start_time += 100000;
        set_time(start_time);

        for (int i = 0; i < 2 * WPM_SAMPLE_PERIODS; i++) {
            advance_time(1000 * WPM_SAMPLE_SECONDS / WPM_SAMPLE_PERIODS + 1);
            set_current_wpm(0);
            decay_wpm();
        }
    }

    void type(int count, uint16_t keycode = KC_A) {
        for (int i = 0; i < count; i++) {
            update_wpm(keycode);
        }
    }
};
