// Copyright 2026 QMK
// SPDX-License-Identifier: GPL-2.0-or-later

#include "../wpm_fixture.hpp"

class WpmLaunchControl : public WpmFixture {};

TEST_F(WpmLaunchControl, DecayingAnEmptyBufferTwiceInOneTickReportsZero) {
    // The fixture leaves the buffer empty with no time elapsed, so the sample
    // duration is zero.
    decay_wpm();

    EXPECT_EQ(get_current_wpm(), 0);
}

TEST_F(WpmLaunchControl, MeasuresOnlyTheTimeSinceTypingStarted) {
    TestDriver driver;

    type(10);
    idle_for(1000);

    // 2 words in ~1s. Averaged over the whole 5s window this would be 24.
    EXPECT_GE(get_current_wpm(), 115);
    EXPECT_LE(get_current_wpm(), 125);
}
