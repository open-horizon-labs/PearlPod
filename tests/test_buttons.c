#include "buttons.h"
#include <assert.h>
#include <stdio.h>

static void assert_idle(pearl_button_action action) {
    assert(!action.volume_delta && !action.plus_hold_started &&
           !action.plus_hold_released && !action.minus_hold_released);
}

static void test_tap(int direction) {
    pearl_buttons b = {.minus={.armed=true},.plus={.armed=true}};
    bool minus = direction < 0, plus = direction > 0;
    assert_idle(pearl_buttons_update(&b,minus,plus,100));
    assert_idle(pearl_buttons_update(&b,false,false,110)); // bounce
    assert_idle(pearl_buttons_update(&b,false,false,150));
    assert_idle(pearl_buttons_update(&b,minus,plus,200));
    assert_idle(pearl_buttons_update(&b,minus,plus,235));
    assert_idle(pearl_buttons_update(&b,false,false,265));
    pearl_button_action action=pearl_buttons_update(&b,false,false,300);
    assert(action.volume_delta==direction*2);
}

static void test_minus_repeat(void) {
    pearl_buttons b = {.minus={.armed=true}};
    assert_idle(pearl_buttons_update(&b,true,false,400));
    assert_idle(pearl_buttons_update(&b,true,false,435));
    assert_idle(pearl_buttons_update(&b,true,false,854));
    assert(pearl_buttons_update(&b,true,false,855).volume_delta==-2);
    assert_idle(pearl_buttons_update(&b,true,false,994));
    assert(pearl_buttons_update(&b,true,false,995).volume_delta==-2);
    assert_idle(pearl_buttons_update(&b,false,false,1000));
    pearl_button_action action=pearl_buttons_update(&b,false,false,1035);
    assert(action.minus_hold_released && !action.volume_delta);
    assert_idle(pearl_buttons_update(&b,false,false,1100));
}

static void test_plus_power_hold(void) {
    pearl_buttons b = {.minus={.armed=true},.plus={.armed=true}};
    uint32_t start=UINT32_MAX-500;
    assert_idle(pearl_buttons_update(&b,false,true,start));
    assert_idle(pearl_buttons_update(&b,false,true,start+35));
    assert_idle(pearl_buttons_update(&b,false,true,start+684));
    pearl_button_action action=pearl_buttons_update(&b,false,true,start+685);
    assert(action.plus_hold_started && !action.volume_delta);
    assert_idle(pearl_buttons_update(&b,true,true,start+1000));
    assert_idle(pearl_buttons_update(&b,true,true,start+1040));
    assert_idle(pearl_buttons_update(&b,true,true,start+1700));
    assert_idle(pearl_buttons_update(&b,false,false,start+1900));
    action=pearl_buttons_update(&b,false,false,start+1935);
    assert(action.plus_hold_released && !action.volume_delta && !action.minus_hold_released);
    assert_idle(pearl_buttons_update(&b,false,false,start+2000));
}

int main(void) {
    test_tap(-1);
    test_tap(1);
    test_minus_repeat();
    test_plus_power_hold();
    puts("Volume taps, minus repeat, one early checkpoint per hardware power hold, and release pass");
}
