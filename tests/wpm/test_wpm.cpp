// Copyright 2026 QMK
// SPDX-License-Identifier: GPL-2.0-or-later

#include "wpm_fixture.hpp"

using testing::_;

// Default configuration: smoothed output, 5 seconds of samples in 25 periods.
// A full buffer covers 4800-5000ms, depending on how far into a period it is.
class Wpm : public WpmFixture {};

TEST_F(Wpm, OnlyTypingKeysAreCounted) {
    for (uint16_t keycode : {KC_A, KC_0, KC_TAB, KC_SPACE, KC_SLASH}) {
        EXPECT_TRUE(wpm_keycode(keycode)) << keycode;
    }
    for (uint16_t keycode : {KC_NO, KC_ENTER, KC_ESCAPE, KC_BACKSPACE, KC_CAPS_LOCK, KC_F1, KC_LEFT_SHIFT}) {
        EXPECT_FALSE(wpm_keycode(keycode)) << keycode;
    }
}

TEST_F(Wpm, WrappedKeycodesAreClassifiedByTheirBasicKeycode) {
    EXPECT_TRUE(wpm_keycode(LSFT_T(KC_A)));
    EXPECT_TRUE(wpm_keycode(LT(1, KC_SPACE)));
    EXPECT_TRUE(wpm_keycode(S(KC_1)));

    EXPECT_FALSE(wpm_keycode(LT(1, KC_ENTER)));
    EXPECT_FALSE(wpm_keycode(MO(1)));
}

TEST_F(Wpm, OnlyKeyPressesOfTypingKeysAreCounted) {
    TestDriver driver;
    auto       key_a  = KeymapKey(0, 0, 0, KC_A);
    auto       key_f1 = KeymapKey(0, 1, 0, KC_F1);
    set_keymap({key_a, key_f1});
    EXPECT_ANY_REPORT(driver).Times(testing::AnyNumber());

    for (int i = 0; i < 10; i++) {
        tap_key(key_a);
        tap_key(key_f1);
    }
    idle_for(1000);

    // 10 presses = 2 words in ~5s. Counting releases or F1 would double it.
    EXPECT_GE(get_current_wpm(), 23);
    EXPECT_LE(get_current_wpm(), 25);
}

TEST_F(Wpm, ASingleKeyPressIsIgnored) {
    TestDriver driver;

    type(1);
    idle_for(1000);

    EXPECT_EQ(get_current_wpm(), 0);
}

TEST_F(Wpm, ReportedValueRisesGradually) {
    TestDriver driver;

    type(50);
    idle_for(50);
    EXPECT_EQ(get_current_wpm(), 0);

    idle_for(100);
    EXPECT_GT(get_current_wpm(), 0);
    EXPECT_LT(get_current_wpm(), 119);

    idle_for(850);
    EXPECT_GE(get_current_wpm(), 119);
    EXPECT_LE(get_current_wpm(), 126);
}

TEST_F(Wpm, ReportedValueNeverJumps) {
    TestDriver driver;

    type(50);
    int previous = get_current_wpm();
    for (int i = 0; i < 6000; i++) {
        idle_for(1);
        int wpm = get_current_wpm();
        ASSERT_LE(std::abs(wpm - previous), 3) << "after " << i << "ms, from " << previous << " to " << wpm;
        previous = wpm;
    }

    EXPECT_EQ(previous, 0);
}

TEST_F(Wpm, SettlesWhenUpdatesAreFurtherApartThanTheSmoothingTime) {
    type(50);
    for (int i = 0; i < 5; i++) {
        advance_time(150);
        decay_wpm();
    }
    // Periods only rotate every 300ms at this rate, so the buffer covers up to
    // 5100ms and takes 7500ms to empty.
    EXPECT_GE(get_current_wpm(), 117);
    EXPECT_LE(get_current_wpm(), 126);

    for (int i = 0; i < 60; i++) {
        advance_time(150);
        decay_wpm();
    }
    EXPECT_EQ(get_current_wpm(), 0);
}

TEST_F(Wpm, IsCappedAt240) {
    TestDriver driver;

    type(200);
    idle_for(1000);

    EXPECT_EQ(get_current_wpm(), 240);
}

TEST_F(Wpm, KeyPressesExpireAfterTheSampleWindow) {
    TestDriver driver;

    type(50);
    idle_for(4500);
    EXPECT_GE(get_current_wpm(), 119);

    idle_for(1500);
    EXPECT_EQ(get_current_wpm(), 0);
}
