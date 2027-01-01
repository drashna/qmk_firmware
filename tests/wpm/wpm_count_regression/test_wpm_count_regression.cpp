// Copyright 2026 QMK
// SPDX-License-Identifier: GPL-2.0-or-later

#include "../wpm_fixture.hpp"

extern "C" {
#include "action_util.h"
}

class WpmCountRegression : public WpmFixture {};

TEST_F(WpmCountRegression, DeletingKeysRemovePressesOrAWholeWord) {
    EXPECT_EQ(wpm_regress_count(KC_A), 0);
    EXPECT_EQ(wpm_regress_count(KC_BACKSPACE), 1);
    EXPECT_EQ(wpm_regress_count(KC_DELETE), 1);
    EXPECT_EQ(wpm_regress_count(LT(1, KC_BACKSPACE)), 1);
    EXPECT_EQ(wpm_regress_count(C(KC_BACKSPACE)), WPM_ESTIMATED_WORD_SIZE);
    EXPECT_EQ(wpm_regress_count(RCTL(KC_DELETE)), WPM_ESTIMATED_WORD_SIZE);

    add_mods(MOD_BIT(KC_LEFT_CTRL));
    EXPECT_EQ(wpm_regress_count(KC_BACKSPACE), WPM_ESTIMATED_WORD_SIZE);
    del_mods(MOD_BIT(KC_LEFT_CTRL));

    set_oneshot_mods(MOD_BIT(KC_RIGHT_CTRL));
    EXPECT_EQ(wpm_regress_count(KC_BACKSPACE), WPM_ESTIMATED_WORD_SIZE);
}

TEST_F(WpmCountRegression, BackspaceRemovesOnePress) {
    TestDriver driver;

    type(20);
    type(1, KC_BACKSPACE);
    idle_for(10);

    // 19 presses
    EXPECT_GE(get_current_wpm(), 45);
    EXPECT_LE(get_current_wpm(), 47);
}

TEST_F(WpmCountRegression, ControlBackspaceRemovesAWholeWord) {
    TestDriver driver;

    type(20);
    type(1, C(KC_BACKSPACE));
    idle_for(10);

    // 15 presses
    EXPECT_GE(get_current_wpm(), 36);
    EXPECT_LE(get_current_wpm(), 37);
}

TEST_F(WpmCountRegression, DeletingMoreThanWasTypedDoesNotCountAgainstNewTyping) {
    TestDriver driver;

    type(3);
    type(10, KC_BACKSPACE);
    idle_for(10);
    EXPECT_EQ(get_current_wpm(), 0);

    type(20);
    idle_for(10);
    EXPECT_GE(get_current_wpm(), 47);
    EXPECT_LE(get_current_wpm(), 50);
}

TEST_F(WpmCountRegression, DeletesApplyToOlderKeypressesAndExpireWithThem) {
    TestDriver driver;

    type(20);
    idle_for(2000);
    type(2, C(KC_BACKSPACE));
    idle_for(10);
    // 10 presses
    EXPECT_GE(get_current_wpm(), 23);
    EXPECT_LE(get_current_wpm(), 25);

    // The typing is now older than the sample window, but the deletes are not
    idle_for(3500);
    type(20);
    idle_for(10);
    EXPECT_GE(get_current_wpm(), 47);
    EXPECT_LE(get_current_wpm(), 50);
}
