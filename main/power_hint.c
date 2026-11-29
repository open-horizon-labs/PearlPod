#include "power_hint.h"
#include "lvgl.h"
static lv_obj_t *panel,*bar,*label;
static lv_timer_t *expiry;
static bool power_progress, power_waking;
static void expire(lv_timer_t *timer){(void)timer;pearl_power_hint_hide();}
void pearl_power_hint_hide(void){
    power_progress=false;
    if(panel)lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);
    if(expiry)lv_timer_pause(expiry);
}
static void dismiss(lv_event_t *event){(void)event;pearl_power_hint_hide();}
static void show(bool held,unsigned percent,bool waking,bool release_plus){
    if(power_progress&&held&&power_waking==waking){
        lv_bar_set_value(bar,percent>100?100:percent,LV_ANIM_OFF);
        return;
    }
    if(!panel){
        panel=lv_obj_create(lv_layer_top());
        lv_obj_set_style_bg_color(panel,lv_color_hex(0x101827),0);
        lv_obj_set_style_bg_opa(panel,LV_OPA_COVER,0);
        lv_obj_set_style_border_color(panel,lv_color_hex(0x39516a),0);
        lv_obj_set_style_border_width(panel,1,0);
        lv_obj_set_style_radius(panel,14,0);
        lv_obj_set_style_pad_all(panel,0,0);
        lv_obj_clear_flag(panel,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(panel,dismiss,LV_EVENT_CLICKED,NULL);
        label=lv_label_create(panel);
        lv_obj_set_style_text_font(label,&lv_font_montserrat_20,0);
        lv_obj_set_style_text_color(label,lv_color_hex(0xfff6dc),0);
        lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);
        bar=lv_bar_create(panel);lv_obj_set_size(bar,248,8);
        lv_obj_set_style_bg_color(bar,lv_color_hex(0x294555),LV_PART_MAIN);
        lv_obj_set_style_bg_opa(bar,LV_OPA_COVER,LV_PART_MAIN);
        lv_obj_align(bar,LV_ALIGN_BOTTOM_MID,0,-17);
        lv_bar_set_range(bar,0,100);
        lv_obj_set_style_bg_color(bar,lv_color_hex(0xffd75e),LV_PART_INDICATOR);
        expiry=lv_timer_create(expire,3000,NULL);
    }
    bool instruction_only=!held&&!waking;
    power_progress=held;
    power_waking=waking;
    if(held||waking)pearl_power_hint_volume_hide();
    lv_obj_set_size(panel,288,instruction_only?44:104);
    lv_obj_align(panel,LV_ALIGN_CENTER,0,instruction_only?145:0);
    lv_label_set_text_static(label,waking?(held?"Keep holding\nto turn on":"Hold - to turn on"):
                         held?"Hold both buttons\nto turn off":
                         release_plus?"Release + to stay on":"Hold both to turn off");
    lv_obj_align(label,instruction_only?LV_ALIGN_CENTER:LV_ALIGN_TOP_MID,0,instruction_only?0:13);
    if(instruction_only)lv_obj_add_flag(bar,LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(bar,LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panel,LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel);
    lv_bar_set_value(bar,percent>100?100:percent,LV_ANIM_OFF);
    if(held||waking||release_plus)lv_timer_pause(expiry);
    else{lv_timer_reset(expiry);lv_timer_resume(expiry);}
}

void pearl_power_hint_update(bool held,unsigned percent){show(held,percent,false,false);}
void pearl_power_hint_plus_limit(void){show(false,0,false,true);}
void pearl_power_hint_wake(bool held,unsigned percent){show(held,percent,true,false);}

static lv_obj_t *volume_panel,*volume_bar,*volume_value,*volume_plus,*volume_minus;
static lv_timer_t *volume_expiry;
void pearl_power_hint_volume_hide(void){
    if(volume_panel)lv_obj_add_flag(volume_panel,LV_OBJ_FLAG_HIDDEN);
    if(volume_expiry)lv_timer_pause(volume_expiry);
}
static void volume_expire(lv_timer_t *timer){(void)timer;pearl_power_hint_volume_hide();}
static lv_obj_t *volume_mark(const char *text,int y){
    lv_obj_t *mark=lv_label_create(volume_panel);
    lv_label_set_text(mark,text);
    lv_obj_set_style_text_font(mark,&lv_font_montserrat_20,0);
    lv_obj_align(mark,LV_ALIGN_TOP_MID,0,y);
    return mark;
}
void pearl_power_hint_volume(int direction,int level){
    if(power_progress)return;
    if(!volume_panel){
        volume_panel=lv_obj_create(lv_layer_top());
        lv_obj_set_size(volume_panel,94,226);
        lv_obj_align(volume_panel,LV_ALIGN_CENTER,125,0);
        lv_obj_clear_flag(volume_panel,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(volume_panel,lv_color_hex(0x101827),0);
        lv_obj_set_style_bg_opa(volume_panel,LV_OPA_COVER,0);
        lv_obj_set_style_border_color(volume_panel,lv_color_hex(0xffd75e),0);
        lv_obj_set_style_border_width(volume_panel,2,0);
        lv_obj_set_style_pad_all(volume_panel,0,0);
        lv_obj_t *heading=volume_mark("Volume",8);
        lv_obj_set_style_text_color(heading,lv_color_hex(0xfff6dc),0);
        volume_plus=volume_mark("+",38);
        volume_bar=lv_bar_create(volume_panel);
        lv_obj_set_size(volume_bar,18,100);
        lv_obj_align(volume_bar,LV_ALIGN_TOP_MID,0,67);
        lv_obj_clear_flag(volume_bar,LV_OBJ_FLAG_CLICKABLE);
        lv_bar_set_range(volume_bar,0,100);
        lv_obj_set_style_bg_color(volume_bar,lv_color_hex(0xffd75e),LV_PART_INDICATOR);
        volume_minus=volume_mark("-",170);
        volume_value=volume_mark("",195);
        lv_obj_set_style_text_color(volume_value,lv_color_hex(0xfff6dc),0);
        volume_expiry=lv_timer_create(volume_expire,1800,NULL);
    }
    lv_obj_set_style_text_color(volume_plus,lv_color_hex(direction>0?0xffd75e:0xfff6dc),0);
    lv_obj_set_style_text_color(volume_minus,lv_color_hex(direction<0?0xffd75e:0xfff6dc),0);
    if(level<0)level=0;
    if(level>100)level=100;
    lv_bar_set_value(volume_bar,level,LV_ANIM_OFF);
    lv_label_set_text_fmt(volume_value,"%d",level);
    lv_obj_clear_flag(volume_panel,LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(volume_panel);
    lv_timer_reset(volume_expiry);
    lv_timer_resume(volume_expiry);
}
