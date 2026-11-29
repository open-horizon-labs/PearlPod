#include "buttons.h"
#include <assert.h>
#include <stdio.h>

static void assert_idle(pearl_button_action action) {
    assert(!action.volume_delta && !action.chord_active && !action.shutdown && !action.show_help && !action.release_plus);
}

static void test_volume(int direction) {
    pearl_buttons b = {0};
    bool minus = direction < 0, plus = direction > 0;
    assert_idle(pearl_buttons_update(&b,false,false,0));
    assert_idle(pearl_buttons_update(&b,minus,plus,100));
    assert_idle(pearl_buttons_update(&b,false,false,110)); // bounce
    assert_idle(pearl_buttons_update(&b,false,false,150));
    assert_idle(pearl_buttons_update(&b,minus,plus,200));
    assert_idle(pearl_buttons_update(&b,minus,plus,235));
    assert_idle(pearl_buttons_update(&b,false,false,265));
    pearl_button_action action=pearl_buttons_update(&b,false,false,300);
    assert(action.volume_delta==direction*2 && !action.show_help && !action.release_plus);

    assert_idle(pearl_buttons_update(&b,minus,plus,400));
    assert_idle(pearl_buttons_update(&b,minus,plus,435));
    assert_idle(pearl_buttons_update(&b,minus,plus,854));
    assert(pearl_buttons_update(&b,minus,plus,855).volume_delta==direction*2);
    assert_idle(pearl_buttons_update(&b,minus,plus,994));
    assert(pearl_buttons_update(&b,minus,plus,995).volume_delta==direction*2);
    assert_idle(pearl_buttons_update(&b,false,false,1000));
    action=pearl_buttons_update(&b,false,false,1035);
    assert(action.show_help && !action.volume_delta);
    assert_idle(pearl_buttons_update(&b,false,false,1100));
}

static void test_hardware_power_limit(void) {
    pearl_buttons b = {.minus={.armed=true},.plus={.armed=true}};
    assert_idle(pearl_buttons_update(&b,false,false,0));
    assert_idle(pearl_buttons_update(&b,false,true,100));
    assert_idle(pearl_buttons_update(&b,false,true,135));
    assert(pearl_buttons_update(&b,false,true,555).volume_delta==2);
    assert(pearl_buttons_update(&b,false,true,975).volume_delta==2);
    pearl_button_action action=pearl_buttons_update(&b,false,true,1035);
    assert(action.release_plus && !action.volume_delta && !action.shutdown);
    assert(pearl_buttons_update(&b,true,true,1100).release_plus);
    action=pearl_buttons_update(&b,true,true,1135);
    assert(action.release_plus && !action.chord_active);
    assert_idle(pearl_buttons_update(&b,false,false,1150));
    assert(pearl_buttons_update(&b,false,false,1185).show_help);
}

int main(void) {
    test_hardware_power_limit();
    test_volume(-1);
    test_volume(1);

    pearl_buttons b = {0};
    assert_idle(pearl_buttons_update(&b,false,false,0));
    assert_idle(pearl_buttons_update(&b,true,false,100));
    assert_idle(pearl_buttons_update(&b,true,false,135));
    assert_idle(pearl_buttons_update(&b,true,true,545)); // second button arrives before repeat
    assert_idle(pearl_buttons_update(&b,true,true,555));
    pearl_button_action action=pearl_buttons_update(&b,true,true,580);
    assert(action.chord_active && !action.progress && !action.volume_delta);
    action=pearl_buttons_update(&b,true,true,1580);
    assert(action.chord_active && action.progress==50);
    action=pearl_buttons_update(&b,true,false,2579);
    assert(action.show_help && !action.shutdown && !action.volume_delta);
    assert_idle(pearl_buttons_update(&b,true,false,3000));
    assert_idle(pearl_buttons_update(&b,false,false,3100));
    assert_idle(pearl_buttons_update(&b,false,false,3135));

    uint32_t start=UINT32_MAX-1000;
    assert_idle(pearl_buttons_update(&b,true,true,start-35));
    action=pearl_buttons_update(&b,true,true,start);
    assert(action.chord_active && !action.progress);
    action=pearl_buttons_update(&b,true,true,start+1999);
    assert(action.chord_active && action.progress==99 && !action.shutdown);
    action=pearl_buttons_update(&b,true,true,start+2000);
    assert(action.shutdown && action.progress==100 && !action.volume_delta);
    assert_idle(pearl_buttons_update(&b,true,true,start+3000));
    assert_idle(pearl_buttons_update(&b,false,true,start+4000));
    assert_idle(pearl_buttons_update(&b,false,false,start+4200));
    assert_idle(pearl_buttons_update(&b,false,false,start+4235));
    puts("Both volume directions, repeat timing, chord priority, cancellation and shutdown pass");
}
