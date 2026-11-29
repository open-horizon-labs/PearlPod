#include "player.h"
#include "media.h"
#include "network.h"
#include "power.h"
#include "power_hint.h"
#include "playback_speed.h"
#include "lvgl.h"
#include "artwork.h"
#include "lyrics.h"
#include "theme.h"
#include "sync.h"
#ifdef PEARL_UI_HOST
#include "platform.h"
#else
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_heap_caps.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern const lv_img_dsc_t pearl_fallback;
static lv_img_dsc_t theme_welcome,theme_farewell;
static const lv_img_dsc_t *theme_image(bool closing){
 const pearl_theme *t=pearl_theme_current();
 uint8_t *pixels=closing?t->farewell.pixels:t->welcome.pixels;
 if(!pixels)return &pearl_fallback;
 lv_img_dsc_t *d=closing?&theme_farewell:&theme_welcome;
 *d=(lv_img_dsc_t){.header={.cf=LV_IMG_CF_TRUE_COLOR,.w=240,.h=240},.data_size=PEARL_THEME_PIXELS,.data=pixels};return d;
}
#define ALBUM_PAGE 8
#define TRACK_PAGE 32
#define THUMB_SIZE 64
static uint32_t bg=0x101827,cream=0xfff6dc,yellow=0xffd75e,teal=0x56ddc5,surface=0x1d2c40;
static pearl_library *lib;
static bool power_asleep,shutting_down;
static lv_obj_t *body,*heading,*status,*transport,*title,*album_label,*art,*time_label,*play_label,*volume_label,*nav,*back,*page_prev,*page_next,*hint;
static lv_obj_t *thumbs[ALBUM_PAGE],*track_rows[TRACK_PAGE];
static lv_img_dsc_t thumb_desc[ALBUM_PAGE],art_desc;
static uint8_t *thumb_pixels[ALBUM_PAGE],*art_pixels;
static bool thumb_requested[ALBUM_PAGE];
static unsigned album_offset,track_offset,art_generation;
static int page=-2,last_track=-2,last_mark=-2;
static int removal_group;
static unsigned removal_track;
static bool choosing_removal;
static lv_obj_t *removal_error,*removal_cancel;
static lv_obj_t *battery,*battery_gauge,*battery_case,*battery_tip,*battery_bars[4],*battery_usb;
static unsigned battery_mv;
static bool battery_usb_host,battery_peeking;
static uint32_t battery_peek_at;
#define BATTERY_PEEK_MS 3000u
static uint32_t last_volume_feedback;
static unsigned *track_offsets,*browse_ids,browse_count;
static int *album_scroll,*track_scroll;
static pearl_view view=PEARL_ALBUMS;
static const char *view_names[]={"Music","Artists","Folders","Playlists","Podcasts","Audiobooks"};
static const pearl_view library_order[]={PEARL_ALBUMS,PEARL_AUDIOBOOKS,PEARL_PODCASTS,PEARL_ARTISTS,PEARL_FOLDERS,PEARL_PLAYLISTS};
static lv_obj_t *spoken_time,*spoken_bar;
static lv_obj_t *speed_value,*speed_slower,*speed_faster;
static bool rendered_spoken;
static unsigned chapter_offset;
#define CHAPTER_PAGE 16u
static QueueHandle_t art_requests,art_results;
static char startup_error[120];
typedef struct {char path[PEARL_PATH];unsigned generation;int slot;} art_request;
typedef struct {uint8_t *pixels;unsigned generation;int slot;} art_result;
static void render(void);
static void show_battery(void){
    if(!battery)return;
    bool show_gauge=battery_peeking&&battery_mv;
    if(!lib||page==-2||page==-9||power_asleep||shutting_down||(!show_gauge&&!battery_usb_host)){
        lv_obj_add_flag(battery,LV_OBJ_FLAG_HIDDEN);
        return;
    }
    int width=show_gauge?(battery_usb_host?84:42):36;
    int right=lv_obj_has_flag(page_next,LV_OBJ_FLAG_HIDDEN)?442:290;
    lv_obj_set_width(battery,width);
    lv_obj_set_x(battery,right-width);
    if(battery_usb_host){
        lv_obj_set_x(battery_usb,show_gauge?48:0);
        lv_obj_set_style_text_color(battery_usb,lv_color_hex(cream),0);
        lv_obj_clear_flag(battery_usb,LV_OBJ_FLAG_HIDDEN);
    }else lv_obj_add_flag(battery_usb,LV_OBJ_FLAG_HIDDEN);
    if(show_gauge)lv_obj_clear_flag(battery_gauge,LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(battery_gauge,LV_OBJ_FLAG_HIDDEN);
    unsigned bars=1+(battery_mv>3600)+(battery_mv>=3750)+(battery_mv>=3950);
    lv_color_t color=lv_color_hex(battery_mv<=3600?yellow:teal);
    lv_obj_set_style_border_color(battery_case,color,0);
    lv_obj_set_style_bg_color(battery_tip,color,0);
    for(unsigned i=0;i<4;i++){
        lv_obj_set_style_bg_color(battery_bars[i],color,0);
        lv_obj_set_style_bg_opa(battery_bars[i],i<bars?LV_OPA_COVER:LV_OPA_20,0);
    }
    lv_obj_clear_flag(battery,LV_OBJ_FLAG_HIDDEN);
}
static void peek_battery(void){
    battery_peeking=true;
    battery_peek_at=lv_tick_get();
    show_battery();
}
void pearl_ui_battery_update(unsigned millivolts,bool usb_host){
    if(battery_mv==millivolts&&battery_usb_host==usb_host)return;
    bool reveal=(!battery_mv&&millivolts)||(!battery_usb_host&&usb_host);
    battery_mv=millivolts;
    battery_usb_host=usb_host;
    if(reveal)peek_battery();
    else show_battery();
}
static pearl_lyrics lyrics;
static lv_obj_t *lyric_lines[3],*lyrics_button,*sync_info,*sync_action,*sync_detail,*sync_context,*sync_count,*sync_timing,*sync_bar;
static int lyric_track=-1,lyric_index=-1;
static bool lyric_follow=true;
static void go_lyrics(lv_event_t *e){page=-6;render();}
static void follow_lyrics(lv_event_t *e){lyric_follow=true;}
static void lyric_move(int step){lyric_follow=false;int next=lyric_index+step;if(next>=0&&(unsigned)next<lyrics.count)lyric_index=next;}
static void lyric_prev(lv_event_t *e){lyric_move(-1);}
static void lyric_next(lv_event_t *e){lyric_move(1);}
static void sync_now(lv_event_t *e){page=-7;render();}
static void sync_action_click(lv_event_t *e);

static lv_obj_t *network_info,*network_buttons[3];
static void wifi_open(lv_event_t *e){page=-5;render();}
static void wifi_setup(lv_event_t *e){pearl_network_setup();}
static void wifi_connect(lv_event_t *e){pearl_network_connect();}
static void wifi_off(lv_event_t *e){pearl_network_off();}
static pearl_collection *group(void){return &lib->collections[page];}
static void rebuild_browse(void){browse_count=0;for(unsigned i=0;i<lib->collection_count;i++)if(lib->collections[i].kind==view&&lib->collections[i].count)browse_ids[browse_count++]=i;album_offset=0;memset(album_scroll,0,(lib->collection_count/ALBUM_PAGE+1)*sizeof(*album_scroll));}
static unsigned available_views(void){
    unsigned views=0;
    for(unsigned i=0;i<lib->collection_count;i++){
        const pearl_collection *collection=&lib->collections[i];
        if(collection->count)views|=1u<<collection->kind;
    }
    return views;
}
static int library_landing(void){
    const unsigned primary=(1u<<PEARL_ALBUMS)|(1u<<PEARL_AUDIOBOOKS)|(1u<<PEARL_PODCASTS);
    unsigned present=available_views()&primary;
    if(!present||(present&(present-1)))return -4;
    view=present==(1u<<PEARL_ALBUMS)?PEARL_ALBUMS:
         present==(1u<<PEARL_AUDIOBOOKS)?PEARL_AUDIOBOOKS:PEARL_PODCASTS;
    return -1;
}
static void choose_view(lv_event_t *e){view=(intptr_t)lv_event_get_user_data(e);rebuild_browse();page=-1;render();}
static void rescan(lv_event_t *e){pearl_library_rescan();}
static lv_obj_t *label(lv_obj_t *parent,const char *text,int x,int y,int w,const lv_font_t *font){
    lv_obj_t *o=lv_label_create(parent);lv_label_set_text(o,text);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,font->line_height+2);lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(cream),0);lv_label_set_long_mode(o,LV_LABEL_LONG_DOT);return o;
}
static lv_obj_t *button(lv_obj_t *parent,const char *text,int x,int y,int w,int h,lv_event_cb_t cb,void *user){
    lv_obj_t *o=lv_btn_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);lv_obj_set_style_bg_color(o,lv_color_hex(yellow),0);lv_obj_set_style_bg_color(o,lv_color_hex(teal),LV_STATE_PRESSED);lv_obj_set_style_radius(o,14,0);lv_obj_set_style_shadow_width(o,0,0);lv_obj_set_style_pad_all(o,0,0);lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *l=label(o,text,0,0,w,&lv_font_montserrat_20);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_set_style_text_color(l,lv_color_hex(bg),0);lv_obj_center(l);lv_obj_add_event_cb(o,cb,LV_EVENT_CLICKED,user);return o;
}
static void save_place(void){if(page==-1)album_scroll[album_offset/ALBUM_PAGE]=lv_obj_get_scroll_y(body);else if(lib&&page>=0&&(unsigned)page<lib->collection_count){track_scroll[page]=lv_obj_get_scroll_y(body);track_offsets[page]=track_offset;}}
static void navigate(int target){if(shutting_down)return;save_place();choosing_removal=false;page=target;render();}
static void sync_action_click(lv_event_t *e){
    (void)e;
    pearl_sync_view s=pearl_sync_snapshot();
    if(s.busy)pearl_sync_cancel();
    else if(s.needs_wifi){wifi_open(e);wifi_setup(e);}
    else if(s.complete&&lib){navigate(-4);}
    else pearl_sync_start();
}
static void go_browse(lv_event_t *e){
    if(shutting_down||!lib)return;
    save_place();
    pearl_view previous=view;
    page=library_landing();
    if(page==-1&&view!=previous)rebuild_browse();
    choosing_removal=false;
    render();
}
static void go_now(lv_event_t *e){navigate(-3);}
static void go_back(lv_event_t *e){if(page==-3){go_browse(e);return;}navigate((page==-6||page==-8||page==-10)?-3:(page==-7||page==-5||page==-1)?-4:-1);}
static void open_album(lv_event_t *e){int target=(intptr_t)lv_event_get_user_data(e);if(target!=page)track_offset=track_offsets[target];navigate(target);}
static void browse_page(int direction){
    save_place();if(page==-1){if(direction<0&&album_offset>=ALBUM_PAGE)album_offset-=ALBUM_PAGE;else if(direction>0&&album_offset+ALBUM_PAGE<browse_count)album_offset+=ALBUM_PAGE;else return;}
    else if(page==-8){const media_item *item=pearl_media_item(lib,pearl_audio_state().track);if(!item)return;if(direction<0&&chapter_offset>=CHAPTER_PAGE)chapter_offset-=CHAPTER_PAGE;else if(direction>0&&chapter_offset+CHAPTER_PAGE<item->chapter_count)chapter_offset+=CHAPTER_PAGE;else return;}
    else if(page>=0){if(direction<0&&track_offset>=TRACK_PAGE)track_offset-=TRACK_PAGE;else if(direction>0&&track_offset+TRACK_PAGE<group()->count)track_offset+=TRACK_PAGE;else return;track_scroll[page]=0;}
    render();
}
static void track_page(lv_event_t *e){browse_page((intptr_t)lv_event_get_user_data(e));}
static void select_track(lv_event_t *e){
    unsigned position=(uintptr_t)lv_event_get_user_data(e);
    save_place();
    if(choosing_removal){
        removal_group=page;
        removal_track=group()->tracks[position];
        page=-9;
    }else{
        pearl_audio_play_collection(page,position);
        page=-3;
    }
    render();
}
static void toggle_removal(lv_event_t *e){(void)e;save_place();choosing_removal=!choosing_removal;render();}
static void cancel_removal(lv_event_t *e){(void)e;page=removal_group;render();}
static void confirm_removal(lv_event_t *e){
    if(!pearl_library_remove(removal_track)){
        lv_label_set_text(removal_error,"Card busy. Try again shortly.");
        return;
    }
    lv_obj_add_state(lv_event_get_target(e),LV_STATE_DISABLED);
    lv_obj_add_state(removal_cancel,LV_STATE_DISABLED);
    lv_label_set_text(removal_error,"Removing download...");
}
static void play(lv_event_t *e){pearl_audio_toggle();}
static void prev(lv_event_t *e){if(pearl_audio_state().spoken)pearl_audio_seek(-30);else pearl_audio_step(-1);}
static void next(lv_event_t *e){if(pearl_audio_state().spoken)pearl_audio_seek(30);else pearl_audio_step(1);}
static void chapters_open(lv_event_t *e){chapter_offset=0;navigate(-8);}
static void chapter_select(lv_event_t *e){pearl_audio_chapter((intptr_t)lv_event_get_user_data(e));navigate(-3);}
static void restart_item(lv_event_t *e){pearl_audio_seek_to(0);}
static void speed_open(lv_event_t *e){(void)e;navigate(-10);}
static void speed_change(lv_event_t *e){
    int direction=(intptr_t)lv_event_get_user_data(e);
    int percent=pearl_audio_state().speed_percent;
    pearl_audio_speed(direction?pearl_speed_step(percent,direction):100);
}
static void show_speed(int percent){
    if(!speed_value)return;
    if(!pearl_speed_valid(percent))percent=100;
    char text[12];snprintf(text,sizeof(text),"%d.%02dx",percent/100,percent%100);
    if(strcmp(lv_label_get_text(speed_value),text))lv_label_set_text(speed_value,text);
    if(speed_slower){
        if(percent<=75)lv_obj_add_state(speed_slower,LV_STATE_DISABLED);else lv_obj_clear_state(speed_slower,LV_STATE_DISABLED);
        if(percent>=200)lv_obj_add_state(speed_faster,LV_STATE_DISABLED);else lv_obj_clear_state(speed_faster,LV_STATE_DISABLED);
    }
}
static void format_time(char *out,size_t size,uint32_t ms){unsigned seconds=ms/1000;if(seconds>=3600)snprintf(out,size,"%u:%02u:%02u",seconds/3600,seconds/60%60,seconds%60);else snprintf(out,size,"%u:%02u",seconds/60,seconds%60);}
static void play_album(lv_event_t *e){if(lib&&page>=0){save_place();pearl_audio_play_collection(page,0);page=-3;render();}}
static void gesture(lv_event_t *e){
    lv_indev_t *input=lv_indev_get_act();if(!input||!lib||shutting_down)return;lv_dir_t dir=lv_indev_get_gesture_dir(input);
    if(page==-6){lv_indev_wait_release(input);if(dir==LV_DIR_TOP)lyric_move(1);else if(dir==LV_DIR_BOTTOM)lyric_move(-1);else if(dir==LV_DIR_RIGHT)navigate(-3);return;}
    if(dir!=LV_DIR_LEFT&&dir!=LV_DIR_RIGHT)return;
    lv_indev_wait_release(input); // Consume the release so a swipe cannot select a track.
    if(page>=0&&dir==LV_DIR_RIGHT)navigate(-1);
    else if(page==-1)browse_page(dir==LV_DIR_LEFT?1:-1);
    else if(page>=0&&dir==LV_DIR_LEFT)browse_page(1);
    else if(page==-3&&dir==LV_DIR_RIGHT)go_browse(e);
}
static uint8_t *load_art(const art_request *r){
    uint8_t *p=NULL;
        if(r->path[0]&&strstr(r->path,".rgb")){FILE *f=fopen(r->path,"rb");if(f){p=heap_caps_malloc(PEARL_ART_SIZE*PEARL_ART_SIZE*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(p&&(fread(p,1,PEARL_ART_SIZE*PEARL_ART_SIZE*2,f)!=PEARL_ART_SIZE*PEARL_ART_SIZE*2||fgetc(f)!=EOF)){free(p);p=NULL;}fclose(f);}}
        if(r->path[0]&&!p)p=pearl_art_pixels(r->path);
        if(p&&r->slot>=0){uint8_t *small=malloc(THUMB_SIZE*THUMB_SIZE*2);if(small)for(int y=0;y<THUMB_SIZE;y++)for(int x=0;x<THUMB_SIZE;x++){int from=((y*PEARL_ART_SIZE/THUMB_SIZE)*PEARL_ART_SIZE+x*PEARL_ART_SIZE/THUMB_SIZE)*2;memcpy(small+(y*THUMB_SIZE+x)*2,p+from,2);}free(p);p=small;}
        return p;
}
static void art_task(void *arg){
    art_request r;while(1){xQueueReceive(art_requests,&r,portMAX_DELAY);uint8_t *p=load_art(&r);
        art_result result={p,r.generation,r.slot};if(xQueueSend(art_results,&result,pdMS_TO_TICKS(50))!=pdTRUE)free(p);
    }
}
static bool request_art(const char *path,int slot){art_request r={.generation=art_generation,.slot=slot};snprintf(r.path,sizeof(r.path),"%s",path?path:"");return xQueueSend(art_requests,&r,0)==pdTRUE;}
static void reset_body(void){
    art_generation++;art_request pending;while(xQueueReceive(art_requests,&pending,0)==pdTRUE){}lv_obj_clean(body);spoken_time=spoken_bar=removal_error=removal_cancel=NULL;title=album_label=art=network_info=lyrics_button=sync_info=sync_action=sync_detail=sync_context=sync_count=sync_timing=sync_bar=NULL;memset(lyric_lines,0,sizeof(lyric_lines));last_track=last_mark=-2;
    speed_value=speed_slower=speed_faster=NULL;
    if(art_pixels){lv_img_cache_invalidate_src(&art_desc);free(art_pixels);art_pixels=NULL;}
    for(unsigned i=0;i<ALBUM_PAGE;i++){lv_img_cache_invalidate_src(&thumb_desc[i]);free(thumb_pixels[i]);thumb_pixels[i]=NULL;thumbs[i]=NULL;thumb_requested[i]=false;}
    memset(track_rows,0,sizeof(track_rows));lv_obj_scroll_to_y(body,0,LV_ANIM_OFF);
}
static void row(const char *name,unsigned count,int index,int y,bool is_album){
    int height=is_album?92:72;lv_obj_t *o=lv_btn_create(body);lv_obj_set_pos(o,0,y);lv_obj_set_size(o,424,height);lv_obj_set_style_bg_color(o,lv_color_hex(surface),0);lv_obj_set_style_bg_color(o,lv_color_hex(0x294555),LV_STATE_PRESSED);lv_obj_set_style_radius(o,12,0);lv_obj_set_style_shadow_width(o,0,0);lv_obj_set_style_pad_all(o,0,0);lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);
    int left=52;if(is_album){left=92;unsigned slot=y/100;thumbs[slot]=lv_img_create(o);lv_img_set_src(thumbs[slot],theme_image(false));lv_img_set_zoom(thumbs[slot],THUMB_SIZE*256/theme_image(false)->header.w);lv_img_set_pivot(thumbs[slot],0,0);lv_obj_set_pos(thumbs[slot],14,14);}
    else {char number[12];snprintf(number,sizeof(number),"%u",(unsigned)(index+1));label(o,number,12,24,36,&lv_font_montserrat_16);track_rows[index-track_offset]=o;}
    lv_obj_t *t=label(o,name,left,is_album?18:10,424-left-12,&lv_font_montserrat_20);
    char line[64]="";
    if(is_album){
        const pearl_collection *collection=&lib->collections[index];
        const media_item *item=count?pearl_media_item(lib,collection->tracks[0]):NULL;
        if(collection->kind==PEARL_AUDIOBOOKS&&item)format_time(line,sizeof(line),item->duration_ms);
        else snprintf(line,sizeof(line),"%u %s%s",count,collection->kind==PEARL_PODCASTS?"episode":"track",count==1?"":"s");
    }else if(group()->tracks[index]==(unsigned)pearl_audio_state().track)snprintf(line,sizeof(line),"Selected track");
    lv_obj_t *sub=label(o,line,left,is_album?52:40,424-left-12,&lv_font_montserrat_16);lv_obj_set_style_text_color(sub,lv_color_hex(teal),0);
    lv_label_set_long_mode(t,LV_LABEL_LONG_SCROLL_CIRCULAR);lv_obj_set_style_anim_speed(t,28,0);lv_obj_add_event_cb(o,is_album?open_album:select_track,LV_EVENT_CLICKED,(void *)(intptr_t)index);
}
static void render_page(void){
    reset_body();lv_label_set_text(lv_obj_get_child(back,0),page==-1?LV_SYMBOL_LIST:LV_SYMBOL_LEFT);lv_obj_add_flag(transport,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(nav,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_prev,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_next,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(volume_label,LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(heading,18,12);lv_obj_set_width(heading,268);lv_obj_set_style_text_align(heading,LV_TEXT_ALIGN_LEFT,0);lv_obj_set_pos(body,18,60);lv_obj_set_size(body,424,304);lv_obj_clear_flag(body,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(body,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_text_align(status,LV_TEXT_ALIGN_LEFT,0);lv_obj_set_style_text_color(status,lv_color_hex(yellow),0);
    lv_obj_set_pos(status,18,367);lv_obj_set_size(status,424,20);lv_obj_clear_flag(hint,LV_OBJ_FLAG_HIDDEN);
    unsigned count=0;bool has_pages=false;
    if(page==-4){
        unsigned available=available_views();
        lv_label_set_text(heading,"Library");lv_obj_set_pos(heading,96,12);
        lv_label_set_text(hint,available?"":"No media on this card.");
        unsigned y=0;
        for(unsigned i=0;i<sizeof(library_order)/sizeof(*library_order);i++){
            pearl_view kind=library_order[i];
            if(!(available&(1u<<kind)))continue;
            button(body,view_names[kind],0,y,424,52,choose_view,(void *)(intptr_t)kind);
            y+=60;
        }
        button(body,"Rescan card",0,y,424,52,rescan,NULL);
        button(body,"WiFi",0,y+60,424,52,wifi_open,NULL);
        button(body,"Sync now",0,y+120,424,52,sync_now,NULL);
        lv_obj_set_style_bg_color(lv_obj_get_child(nav,0),lv_color_hex(teal),0);
        return;
    }else if(page==-7){
        lv_label_set_text(heading,"Sync library");lv_obj_set_pos(heading,96,12);lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(hint,"Only changed files are copied.");
        sync_info=label(body,"",0,4,424,&lv_font_montserrat_28);lv_label_set_long_mode(sync_info,LV_LABEL_LONG_SCROLL_CIRCULAR);lv_obj_set_style_text_color(sync_info,lv_color_hex(yellow),0);
        sync_detail=label(body,"",0,48,424,&lv_font_montserrat_20);lv_obj_set_height(sync_detail,30);lv_label_set_long_mode(sync_detail,LV_LABEL_LONG_SCROLL_CIRCULAR);
        sync_context=label(body,"",0,84,424,&lv_font_montserrat_16);lv_obj_set_height(sync_context,44);lv_label_set_long_mode(sync_context,LV_LABEL_LONG_WRAP);lv_obj_set_style_text_color(sync_context,lv_color_hex(teal),0);
        sync_count=label(body,"",0,138,424,&lv_font_montserrat_20);
        sync_bar=lv_bar_create(body);lv_obj_set_pos(sync_bar,0,172);lv_obj_set_size(sync_bar,424,10);lv_bar_set_range(sync_bar,0,100);lv_obj_set_style_bg_color(sync_bar,lv_color_mix(lv_color_hex(cream),lv_color_hex(bg),102),LV_PART_MAIN);lv_obj_set_style_bg_opa(sync_bar,LV_OPA_COVER,LV_PART_MAIN);lv_obj_set_style_bg_opa(sync_bar,LV_OPA_COVER,LV_PART_INDICATOR);lv_obj_set_style_bg_color(sync_bar,lv_color_hex(teal),LV_PART_INDICATOR);lv_obj_set_style_radius(sync_bar,5,LV_PART_MAIN);lv_obj_set_style_radius(sync_bar,5,LV_PART_INDICATOR);lv_obj_set_style_border_width(sync_bar,0,LV_PART_MAIN);lv_obj_set_style_shadow_width(sync_bar,0,LV_PART_MAIN);
        sync_timing=label(body,"",0,198,424,&lv_font_montserrat_20);
        sync_action=button(body,"Start sync",0,236,424,64,sync_action_click,NULL);return;
    }else if(page==-5){
        lv_label_set_text(heading,"WiFi");lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_set_pos(heading,96,12);lv_label_set_text(hint,"Setup is for a grown-up.");network_info=label(body,"WiFi is off",0,0,424,&lv_font_montserrat_20);lv_obj_set_height(network_info,88);lv_label_set_long_mode(network_info,LV_LABEL_LONG_WRAP);network_buttons[0]=button(body,"Set up WiFi",0,100,424,60,wifi_setup,NULL);network_buttons[1]=button(body,"Connect for diagnostics",0,172,424,60,wifi_connect,NULL);network_buttons[2]=button(body,"Turn WiFi off",0,244,424,60,wifi_off,NULL);return;
    }else if(page==-1){
        lv_label_set_text(heading,view_names[view]);lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_set_pos(heading,96,12);lv_obj_set_width(heading,194);lv_label_set_text(hint,browse_count>3?"Swipe up to explore":"");
        if(!browse_count){label(body,"No items in this view.",0,25,420,&lv_font_montserrat_24);return;}
        count=browse_count-album_offset;if(count>ALBUM_PAGE)count=ALBUM_PAGE;for(unsigned i=0;i<count;i++){unsigned index=browse_ids[album_offset+i];pearl_collection *c=&lib->collections[index];row(c->title,c->count,index,i*100,true);}
        has_pages=browse_count>ALBUM_PAGE;lv_obj_scroll_to_y(body,album_scroll[album_offset/ALBUM_PAGE],LV_ANIM_OFF);
        if(has_pages)lv_label_set_text(hint,"Swipe left / right for more");
    }else if(page>=0&&lib&&(unsigned)page<lib->collection_count){
        pearl_collection *a=group();lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_set_pos(heading,96,12);lv_obj_set_width(heading,194);lv_label_set_text(heading,a->title);
        if(choosing_removal)button(body,"Done",0,0,424,64,toggle_removal,NULL);
        else {
            button(body,a->kind>=PEARL_PODCASTS?LV_SYMBOL_PLAY "  Play / resume":LV_SYMBOL_PLAY "  Play all",0,0,204,64,play_album,NULL);
            button(body,"Remove...",220,0,204,64,toggle_removal,NULL);
        }
        count=a->count-track_offset;if(count>TRACK_PAGE)count=TRACK_PAGE;for(unsigned i=0;i<count;i++){unsigned t=a->tracks[track_offset+i];const media_item *item=pearl_media_item(lib,t);row(item&&media_kind_resumes(item->kind)?item->title:lib->tracks[t].title,0,track_offset+i,76+i*80,false);}
        has_pages=a->count>TRACK_PAGE;lv_label_set_text(hint,choosing_removal?"Choose a download to remove":"Swipe right to return");lv_obj_scroll_to_y(body,track_scroll[page],LV_ANIM_OFF);
    }else if(page==-9){
        lv_obj_add_flag(nav,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(hint,LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(body,LV_OBJ_FLAG_SCROLLABLE);
        lv_label_set_text(heading,"");
        const media_item *item=pearl_media_item(lib,removal_track);
        lv_obj_t *question=label(body,"Remove from card?",52,31,320,&lv_font_montserrat_28);
        lv_obj_set_style_text_align(question,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_t *name=label(body,item?item->title:lib->tracks[removal_track].title,44,83,336,&lv_font_montserrat_24);
        lv_obj_set_height(name,60);lv_obj_set_style_text_align(name,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_t *detail=label(body,"Only the copy on this player will be removed.",52,155,320,&lv_font_montserrat_20);
        lv_obj_set_height(detail,52);lv_label_set_long_mode(detail,LV_LABEL_LONG_WRAP);lv_obj_set_style_text_align(detail,LV_TEXT_ALIGN_CENTER,0);
        removal_cancel=button(body,"Cancel",42,222,162,60,cancel_removal,NULL);
        lv_obj_set_style_bg_color(removal_cancel,lv_color_hex(surface),0);
        lv_obj_set_style_text_color(lv_obj_get_child(removal_cancel,0),lv_color_hex(cream),0);
        button(body,"Remove",220,222,162,60,confirm_removal,NULL);
        removal_error=label(body,"",52,284,320,&lv_font_montserrat_16);
        lv_obj_set_style_text_align(removal_error,LV_TEXT_ALIGN_CENTER,0);
    }else if(page==-10){
        lv_label_set_text(heading,"Playback speed");lv_obj_set_pos(heading,96,12);lv_label_set_text(hint,"");
        lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(nav,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(body,LV_OBJ_FLAG_SCROLLABLE);
        speed_value=label(body,"",52,34,320,&lv_font_montserrat_28);
        lv_obj_set_style_text_align(speed_value,LV_TEXT_ALIGN_CENTER,0);
        speed_slower=button(body,"Slower",40,112,160,64,speed_change,(void *)(intptr_t)-1);
        speed_faster=button(body,"Faster",224,112,160,64,speed_change,(void *)(intptr_t)1);
        button(body,"Normal speed",116,204,192,60,speed_change,NULL);
        show_speed(pearl_audio_state().speed_percent);
    }else if(page==-8){
        lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(heading,"Chapters");lv_obj_set_pos(heading,96,12);lv_label_set_text(hint,"Choose a chapter; Play stays under your control.");
        pearl_state state=pearl_audio_state();const media_item *item=pearl_media_item(lib,state.track);
        if(!item||!item->chapter_count)label(body,"No chapter list for this item.",0,24,424,&lv_font_montserrat_24);
        else {count=item->chapter_count-chapter_offset;if(count>CHAPTER_PAGE)count=CHAPTER_PAGE;has_pages=item->chapter_count>CHAPTER_PAGE;for(unsigned j=0;j<count;j++){unsigned n=chapter_offset+j;char when[24],line[192];format_time(when,sizeof(when),item->chapters[n].start_ms);snprintf(line,sizeof(line),"%s  %s",when,item->chapters[n].title);button(body,line,0,j*72,424,64,chapter_select,(void *)(intptr_t)n);}}
    }else if(page==-6){
        lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_set_pos(heading,96,12);lv_label_set_text(heading,"Lyrics");lv_label_set_text(hint,"Swipe to browse. Follow keeps your place.");
        pearl_state state=pearl_audio_state();
        if(state.track!=lyric_track){pearl_lyrics_free(&lyrics);lyric_track=state.track;lyric_index=-1;lyric_follow=true;if(state.track>=0&&(unsigned)state.track<lib->track_count)pearl_lyrics_load(lib->tracks[state.track].lyrics,&lyrics);}
        if(!lyrics.text){label(body,"No lyrics for this song yet.",0,80,424,&lv_font_montserrat_24);}
        else if(!lyrics.timed){lyric_lines[1]=label(body,lyrics.text,0,0,424,&lv_font_montserrat_24);lv_label_set_long_mode(lyric_lines[1],LV_LABEL_LONG_WRAP);lv_obj_set_height(lyric_lines[1],LV_SIZE_CONTENT);lv_label_set_text(hint,"Untimed lyrics - swipe up to read");}
        else{for(int i=0;i<3;i++){lyric_lines[i]=label(body,"",0,i*76,424,i==1?&lv_font_montserrat_24:&lv_font_montserrat_20);lv_obj_set_height(lyric_lines[i],68);lv_label_set_long_mode(lyric_lines[i],LV_LABEL_LONG_WRAP);lv_obj_set_style_text_color(lyric_lines[i],lv_color_hex(i==1?yellow:teal),0);}button(body,LV_SYMBOL_UP,0,240,80,56,lyric_prev,NULL);button(body,"Follow",96,240,232,56,follow_lyrics,NULL);button(body,LV_SYMBOL_DOWN,344,240,80,56,lyric_next,NULL);lv_obj_clear_flag(body,LV_OBJ_FLAG_SCROLLABLE);}
    }else if(page==-3){
        lv_obj_add_flag(nav,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(transport,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(volume_label,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(hint,LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(heading,96,14);lv_obj_set_width(heading,244);lv_label_set_text(heading,"Now playing");lv_obj_set_size(body,424,302);lv_obj_clear_flag(body,LV_OBJ_FLAG_SCROLLABLE);
        lyrics_button=button(body,"Lyrics",0,0,84,56,go_lyrics,NULL);lv_obj_add_flag(lyrics_button,LV_OBJ_FLAG_HIDDEN);
        art=lv_img_create(body);lv_img_set_src(art,theme_image(false));lv_obj_set_pos(art,92,0);lv_img_set_pivot(art,0,0);lv_img_set_zoom(art,240*256/theme_image(false)->header.w);
        title=label(body,"Go back to choose something",0,248,424,&lv_font_montserrat_24);lv_label_set_long_mode(title,LV_LABEL_LONG_SCROLL_CIRCULAR);lv_obj_set_style_anim_speed(title,28,0);lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
        album_label=label(body,"",0,278,328,&lv_font_montserrat_16);lv_label_set_long_mode(album_label,LV_LABEL_LONG_SCROLL_CIRCULAR);lv_obj_set_style_anim_speed(album_label,24,0);
        lv_obj_set_pos(status,18,358);lv_obj_set_size(status,424,18);
        pearl_state current=pearl_audio_state();rendered_spoken=current.spoken;
        lv_label_set_text(lv_obj_get_child(lv_obj_get_child(transport,0),0),current.spoken?"-30s":LV_SYMBOL_PREV);
        lv_label_set_text(lv_obj_get_child(lv_obj_get_child(transport,2),0),current.spoken?"+30s":LV_SYMBOL_NEXT);
        if(current.spoken){
            lv_obj_set_pos(art,152,0);lv_img_set_zoom(art,120*256/theme_image(false)->header.w);
            lv_obj_t *speed_caption=label(body,"Speed",286,14,104,&lv_font_montserrat_16);
            lv_obj_set_style_text_align(speed_caption,LV_TEXT_ALIGN_CENTER,0);
            speed_value=lv_obj_get_child(button(body,"",286,38,104,50,speed_open,NULL),0);
            show_speed(current.speed_percent);
            lv_obj_set_pos(title,0,128);lv_obj_set_pos(album_label,0,162);lv_obj_set_width(album_label,424);
            spoken_time=label(body,"",0,190,424,&lv_font_montserrat_20);lv_obj_set_style_text_align(spoken_time,LV_TEXT_ALIGN_CENTER,0);
            spoken_bar=lv_bar_create(body);lv_obj_set_pos(spoken_bar,0,222);lv_obj_set_size(spoken_bar,424,8);lv_bar_set_range(spoken_bar,0,1000);lv_obj_set_style_bg_color(spoken_bar,lv_color_hex(teal),LV_PART_INDICATOR);
            button(body,"Chapters",0,242,204,52,chapters_open,NULL);button(body,"Restart",220,242,204,52,restart_item,NULL);
        }
    }
    if(has_pages){lv_obj_clear_flag(page_prev,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(page_next,LV_OBJ_FLAG_HIDDEN);bool before=page==-1?album_offset>0:page==-8?chapter_offset>0:track_offset>0;const media_item *chapter_item=page==-8?pearl_media_item(lib,pearl_audio_state().track):NULL;bool after=page==-1?album_offset+count<browse_count:page==-8?chapter_item&&chapter_offset+count<chapter_item->chapter_count:track_offset+count<group()->count;
        if(before)lv_obj_clear_state(page_prev,LV_STATE_DISABLED);else lv_obj_add_state(page_prev,LV_STATE_DISABLED);if(after)lv_obj_clear_state(page_next,LV_STATE_DISABLED);else lv_obj_add_state(page_next,LV_STATE_DISABLED);
    }else if(page!=-3)lv_obj_set_width(heading,348);
    // Highlight Browse while choosing what to hear.
    lv_obj_set_style_bg_color(lv_obj_get_child(nav,0),lv_color_hex(page==-1?teal:yellow),0);
}
static void render(void){
    if(shutting_down)return;
    render_page();
    show_battery();
}
static void tick(lv_timer_t *timer){
    if(battery_peeking&&lv_tick_elaps(battery_peek_at)>=BATTERY_PEEK_MS){
        battery_peeking=false;
        show_battery();
    }
    pearl_state s=pearl_audio_state();
    if(s.volume_feedback!=last_volume_feedback){
        last_volume_feedback=s.volume_feedback;
        if(lib&&!power_asleep&&!shutting_down)pearl_power_hint_volume(s.volume_direction,s.volume);
    }
    if(power_asleep||shutting_down){art_result r;while(xQueueReceive(art_results,&r,0)==pdTRUE)free(r.pixels);return;}
    if(network_info){pearl_network_state n=pearl_network_snapshot();char info[400];if(n.setup)snprintf(info,sizeof(info),"%s\n\nNetwork: %s\nJoin without a password\nOpen http://192.168.4.1\n%s",n.message,n.ap_ssid,n.scanning?"Finding networks...":"");else snprintf(info,sizeof(info),"%s%s%s",n.message,n.connected?"\nIP: ":"",n.connected?n.ip:"");lv_label_set_text(network_info,info);int height=n.setup?220:88;lv_obj_set_height(network_info,height);for(int i=0;i<3;i++)lv_obj_set_y(network_buttons[i],height+12+i*72);}
    if(sync_info){
        pearl_sync_view s=pearl_sync_snapshot();
        lv_label_set_text(sync_info,s.title);lv_label_set_text(sync_detail,s.detail);lv_label_set_text(sync_context,s.context);lv_label_set_text(sync_count,s.count);lv_label_set_text(sync_timing,s.timing);
        lv_obj_set_height(sync_context,s.count[0]?44:102);
        if(s.determinate)lv_obj_clear_flag(sync_bar,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(sync_bar,LV_OBJ_FLAG_HIDDEN);
        lv_bar_set_value(sync_bar,s.percent,LV_ANIM_OFF);
        lv_label_set_text(lv_obj_get_child(sync_action,0),s.busy?"Cancel sync":s.needs_wifi?"Set up WiFi":s.complete?"Open library":"Start sync");
        char ready[64];snprintf(ready,sizeof(ready),"%u playlist%s saved",s.playlists_ready,s.playlists_ready==1?"":"s");
        lv_label_set_text(hint,s.needs_wifi?"":s.playlists_ready?ready:"Only changed files are copied.");
    }
    if(!lib)return;
    show_speed(s.speed_percent);if(page!=-6&&s.track!=lyric_track&&lyrics.text){pearl_lyrics_free(&lyrics);lyric_track=-1;}char text[160];snprintf(text,sizeof(text),"Vol %d",s.volume);lv_label_set_text(volume_label,text);
    lv_label_set_text(status,page==-9?"":s.error[0]?s.error:startup_error);bool error=s.error[0]||startup_error[0];if(error)lv_obj_add_flag(hint,LV_OBJ_FLAG_HIDDEN);else if(page!=-3&&page!=-9)lv_obj_clear_flag(hint,LV_OBJ_FLAG_HIDDEN);
    if(page==-3&&title){
        if(s.spoken!=rendered_spoken){render();return;}
        if(s.track!=last_track){last_track=s.track;art_generation++;art_request pending;while(xQueueReceive(art_requests,&pending,0)==pdTRUE){}lv_img_cache_invalidate_src(&art_desc);free(art_pixels);art_pixels=NULL;if(s.track>=0&&(unsigned)s.track<lib->track_count){pearl_track *t=&lib->tracks[s.track];lv_label_set_text(title,t->title);if(t->lyrics&&!s.spoken)lv_obj_clear_flag(lyrics_button,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(lyrics_button,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(album_label,lib->albums[t->album].title);lv_img_set_src(art,theme_image(false));lv_img_set_pivot(art,0,0);lv_img_set_zoom(art,(s.spoken?120:240)*256/theme_image(false)->header.w);request_art(lib->albums[t->album].art[0]?lib->albums[t->album].art:t->path,-1);}}
        lv_label_set_text(play_label,s.paused?LV_SYMBOL_PLAY:LV_SYMBOL_PAUSE);lv_obj_set_style_bg_color(lv_obj_get_parent(play_label),lv_color_hex(s.paused?yellow:teal),0);lv_label_set_text(heading,s.track<0?"No selection":s.paused?"Paused":"Now playing");
        if(s.spoken&&spoken_time){const media_item *item=pearl_media_item(lib,s.track);if(item){lv_label_set_text(title,item->title);const char *context=item->artist;for(unsigned n=0;n<item->chapter_count;n++)if(s.milliseconds>=item->chapters[n].start_ms)context=item->chapters[n].title;lv_label_set_text(album_label,context);}
        char elapsed[24],duration[24];format_time(elapsed,sizeof(elapsed),s.milliseconds);format_time(duration,sizeof(duration),s.duration_ms);snprintf(text,sizeof(text),"%s / %s%s",elapsed,duration,s.completed?"  Finished":s.seeking?"  Seeking":"");lv_label_set_text(spoken_time,text);lv_bar_set_value(spoken_bar,s.duration_ms?(uint64_t)s.milliseconds*1000/s.duration_ms:0,LV_ANIM_OFF);lv_obj_add_flag(time_label,LV_OBJ_FLAG_HIDDEN);}
        else{snprintf(text,sizeof(text),"%u:%02u",(unsigned)(s.seconds/60),(unsigned)(s.seconds%60));lv_label_set_text(time_label,text);lv_obj_clear_flag(time_label,LV_OBJ_FLAG_HIDDEN);}
    }else lv_obj_add_flag(time_label,LV_OBJ_FLAG_HIDDEN);
    if(page==-6){
        if(s.track!=lyric_track){render();return;}
        if(lyrics.timed){if(lyric_follow)lyric_index=pearl_lyrics_at(&lyrics,s.milliseconds);for(int i=0;i<3;i++){int index=lyric_index+i-1;lv_label_set_text(lyric_lines[i],index>=0&&(unsigned)index<lyrics.count?lyrics.cues[index].text:"");}}
    }
    if(page>=0&&s.track!=last_mark){last_mark=s.track;pearl_collection *a=group();for(unsigned i=0;i<TRACK_PAGE&&track_rows[i];i++){bool active=a->tracks[track_offset+i]==(unsigned)s.track;lv_obj_set_style_bg_color(track_rows[i],lv_color_hex(active?0x284b50:surface),0);lv_label_set_text(lv_obj_get_child(track_rows[i],2),active?"Selected track":"");}}
    if(page==-1){lv_area_t area;lv_obj_get_coords(body,&area);for(unsigned i=0;i<ALBUM_PAGE&&thumbs[i];i++){lv_area_t bounds;lv_obj_get_coords(lv_obj_get_parent(thumbs[i]),&bounds);if(!thumb_requested[i]&&bounds.y2>=area.y1&&bounds.y1<=area.y2){pearl_collection *c=&lib->collections[browse_ids[album_offset+i]];if(c->count){pearl_track *t=&lib->tracks[c->tracks[0]];pearl_album *a=&lib->albums[t->album];thumb_requested[i]=request_art(a->art[0]?a->art:t->path,i);}else thumb_requested[i]=true;}}}
    art_result r;while(xQueueReceive(art_results,&r,0)==pdTRUE){
        if(r.generation==art_generation&&r.pixels&&r.slot<0&&art){lv_img_cache_invalidate_src(&art_desc);uint8_t *old=art_pixels;art_pixels=r.pixels;art_desc=(lv_img_dsc_t){.header={.cf=LV_IMG_CF_TRUE_COLOR,.w=PEARL_ART_SIZE,.h=PEARL_ART_SIZE},.data_size=PEARL_ART_SIZE*PEARL_ART_SIZE*2,.data=art_pixels};lv_img_set_zoom(art,(pearl_audio_state().spoken?120:240)*256/PEARL_ART_SIZE);lv_img_set_src(art,&art_desc);free(old);}
        else if(r.generation==art_generation&&r.pixels&&r.slot>=0&&r.slot<ALBUM_PAGE&&thumbs[r.slot]){int i=r.slot;thumb_pixels[i]=r.pixels;thumb_desc[i]=(lv_img_dsc_t){.header={.cf=LV_IMG_CF_TRUE_COLOR,.w=THUMB_SIZE,.h=THUMB_SIZE},.data_size=THUMB_SIZE*THUMB_SIZE*2,.data=r.pixels};lv_img_set_zoom(thumbs[i],256);lv_img_set_src(thumbs[i],&thumb_desc[i]);}
        else free(r.pixels);
    }
}
static void lifecycle_screen(bool closing){
    reset_body();
    lv_obj_t *controls[]={back,page_prev,page_next,transport,time_label,volume_label,nav,hint,battery};
    for(unsigned i=0;i<sizeof(controls)/sizeof(controls[0]);i++)lv_obj_add_flag(controls[i],LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(heading,18,36);lv_obj_set_width(heading,424);lv_obj_set_style_text_align(heading,LV_TEXT_ALIGN_CENTER,0);
    const pearl_theme *t=pearl_theme_current();
    const pearl_theme_scene *scene=closing?&t->farewell:&t->welcome;
    lv_label_set_text(heading,scene->heading);
    lv_obj_set_pos(body,18,100);lv_obj_set_size(body,424,304);lv_obj_clear_flag(body,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *welcome=lv_img_create(body);lv_img_set_src(welcome,theme_image(closing));lv_img_set_pivot(welcome,0,0);lv_img_set_zoom(welcome,240*256/theme_image(closing)->header.w);lv_obj_set_pos(welcome,92,0);
    lv_obj_t *message=label(body,scene->phrase,0,258,424,&lv_font_montserrat_20);
    lv_obj_set_style_text_align(message,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_set_pos(status,18,410);lv_obj_set_size(status,424,24);lv_obj_set_style_text_align(status,LV_TEXT_ALIGN_CENTER,0);lv_obj_set_style_text_color(status,lv_color_hex(teal),0);
    lv_label_set_text(status,closing?"Turning off...":"Opening library...");
}
void pearl_ui_shutdown_begin(void){
    if(shutting_down)return;
    save_place();pearl_power_hint_volume_hide();shutting_down=true;pearl_lyrics_free(&lyrics);lyric_track=-1;
    lifecycle_screen(true);
}
void pearl_ui_shutdown_cancel(const char *reason){
    if(!shutting_down)return;
    shutting_down=false;
    if(lib){render();snprintf(startup_error,sizeof(startup_error),"%s",reason?reason:"");tick(NULL);}
    else{lifecycle_screen(false);lv_label_set_text(status,reason?reason:"Card not ready. Restart to try again.");}
}
static lv_obj_t *battery_part(lv_obj_t *parent,int x,int y,int width,int height){
    lv_obj_t *part=lv_obj_create(parent);
    lv_obj_remove_style_all(part);
    lv_obj_clear_flag(part,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(part,x,y);
    lv_obj_set_size(part,width,height);
    return part;
}
void pearl_ui_start(void){
    lv_obj_t *screen=lv_scr_act();lv_obj_set_style_bg_color(screen,lv_color_hex(bg),0);lv_obj_set_style_pad_all(screen,0,0);lv_obj_clear_flag(screen,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_event_cb(screen,gesture,LV_EVENT_GESTURE,NULL);
    heading=label(screen,"Hello!",18,12,424,&lv_font_montserrat_28);
    battery=battery_part(screen,358,43,84,16);
    battery_gauge=battery_part(battery,0,3,42,12);
    battery_usb=label(battery,"USB",48,0,36,&lv_font_montserrat_16);
    battery_case=battery_part(battery_gauge,0,0,38,12);
    lv_obj_set_style_border_width(battery_case,1,0);
    lv_obj_set_style_radius(battery_case,2,0);
    battery_tip=battery_part(battery_gauge,38,3,3,6);
    lv_obj_set_style_bg_opa(battery_tip,LV_OPA_COVER,0);
    for(unsigned i=0;i<4;i++)battery_bars[i]=battery_part(battery_gauge,3+i*8,3,6,6);
    body=lv_obj_create(screen);lv_obj_set_pos(body,18,60);lv_obj_set_size(body,424,304);lv_obj_set_style_bg_opa(body,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(body,0,0);lv_obj_set_style_pad_all(body,0,0);lv_obj_set_scroll_dir(body,LV_DIR_VER);
    back=button(screen,LV_SYMBOL_LEFT,18,4,64,52,go_back,NULL);
    page_prev=button(screen,LV_SYMBOL_LEFT,298,4,64,52,track_page,(void *)(intptr_t)-1);page_next=button(screen,LV_SYMBOL_RIGHT,378,4,64,52,track_page,(void *)(intptr_t)1);
    transport=lv_obj_create(screen);lv_obj_set_pos(transport,18,378);lv_obj_set_size(transport,424,76);lv_obj_set_style_bg_opa(transport,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(transport,0,0);lv_obj_set_style_pad_all(transport,0,0);lv_obj_clear_flag(transport,LV_OBJ_FLAG_SCROLLABLE);
    button(transport,LV_SYMBOL_PREV,0,4,112,68,prev,NULL);lv_obj_t *p=button(transport,LV_SYMBOL_PLAY,128,0,168,76,play,NULL);play_label=lv_obj_get_child(p,0);lv_obj_set_style_text_font(play_label,&lv_font_montserrat_28,0);button(transport,LV_SYMBOL_NEXT,312,4,112,68,next,NULL);
    time_label=label(screen,"0:00",356,338,86,&lv_font_montserrat_16);lv_obj_set_style_text_align(time_label,LV_TEXT_ALIGN_RIGHT,0);volume_label=label(screen,"Vol 20",356,18,86,&lv_font_montserrat_16);lv_obj_set_style_text_align(volume_label,LV_TEXT_ALIGN_RIGHT,0);
    nav=lv_obj_create(screen);lv_obj_set_pos(nav,18,390);lv_obj_set_size(nav,424,64);lv_obj_set_style_bg_opa(nav,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(nav,0,0);lv_obj_set_style_pad_all(nav,0,0);lv_obj_clear_flag(nav,LV_OBJ_FLAG_SCROLLABLE);button(nav,LV_SYMBOL_LIST "  Browse",0,0,204,64,go_browse,NULL);button(nav,LV_SYMBOL_AUDIO "  Playing",220,0,204,64,go_now,NULL);
    hint=label(screen,"",18,367,424,&lv_font_montserrat_16);lv_obj_set_style_text_color(hint,lv_color_hex(teal),0);status=label(screen,"",18,367,424,&lv_font_montserrat_16);lv_obj_set_style_text_color(status,lv_color_hex(yellow),0);
    lv_obj_add_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_prev,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_next,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(transport,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(time_label,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(volume_label,LV_OBJ_FLAG_HIDDEN);
    art_requests=xQueueCreate(ALBUM_PAGE+1,sizeof(art_request));art_results=xQueueCreate(ALBUM_PAGE+1,sizeof(art_result));xTaskCreate(art_task,"artwork",16384,NULL,1,NULL);lv_timer_create(tick,150,NULL);
    lifecycle_screen(false);
}
void pearl_ui_ready(pearl_library *l,const char *err){choosing_removal=false;pearl_lyrics_free(&lyrics);lyric_track=-1;free(track_offsets);free(track_scroll);free(album_scroll);free(browse_ids);lib=l;track_offsets=calloc(l->collection_count+1,sizeof(*track_offsets));track_scroll=calloc(l->collection_count+1,sizeof(*track_scroll));album_scroll=calloc(l->collection_count/ALBUM_PAGE+1,sizeof(*album_scroll));browse_ids=calloc(l->collection_count+1,sizeof(*browse_ids));if(!track_offsets||!track_scroll||!album_scroll||!browse_ids){page=-2;lib=NULL;show_battery();if(shutting_down)return;reset_body();lv_obj_add_flag(nav,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(transport,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_prev,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_next,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(heading,"Library too large");lv_label_set_text(status,"Reduce the card library, then restart.");return;}int landing=library_landing();rebuild_browse();snprintf(startup_error,sizeof(startup_error),"%s",err?err:"");if(!startup_error[0]&&l->media_recovered)snprintf(startup_error,sizeof(startup_error),"Recovered previous library. Sync again.");if(!startup_error[0]&&l->skipped)snprintf(startup_error,sizeof(startup_error),"Skipped %u entries; check paths/playlists.",l->skipped);page=landing;render();if(!power_asleep&&!shutting_down)peek_battery();}

void pearl_ui_scanning(void){lv_obj_add_flag(battery,LV_OBJ_FLAG_HIDDEN);if(shutting_down){page=-2;lib=NULL;return;}save_place();page=-2;reset_body();lv_label_set_text(lv_obj_get_child(back,0),page==-1?LV_SYMBOL_LIST:LV_SYMBOL_LEFT);lv_obj_add_flag(transport,LV_OBJ_FLAG_HIDDEN);lv_label_set_text(heading,"Scanning card...");lv_label_set_text(hint,"");lv_label_set_text(status,"");lv_obj_add_flag(nav,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(back,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_prev,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(page_next,LV_OBJ_FLAG_HIDDEN);lib=NULL;}

void pearl_ui_removing(void){pearl_ui_scanning();if(!shutting_down){lv_label_set_text(heading,"Removing download...");lv_label_set_text(hint,"");}}

void pearl_ui_power(bool asleep){power_asleep=asleep;if(asleep){pearl_power_hint_hide();pearl_power_hint_volume_hide();battery_peeking=false;show_battery();if(!shutting_down)save_place();reset_body();pearl_lyrics_free(&lyrics);lyric_track=-1;}else if(lib){render();peek_battery();}}

void pearl_ui_theme_ready(void){
 const pearl_theme *t=pearl_theme_current();bg=t->background;surface=t->surface;cream=t->text;yellow=t->accent;teal=t->secondary;
 lv_obj_set_style_bg_color(lv_scr_act(),lv_color_hex(bg),0);
 show_battery();
 lv_obj_t *texts[]={heading,time_label,volume_label};
 for(unsigned i=0;i<3;i++)lv_obj_set_style_text_color(texts[i],lv_color_hex(cream),0);
 lv_obj_set_style_text_color(hint,lv_color_hex(teal),0);
 lv_obj_t *buttons[]={back,page_prev,page_next,lv_obj_get_child(nav,0),lv_obj_get_child(nav,1),lv_obj_get_child(transport,0),lv_obj_get_child(transport,1),lv_obj_get_child(transport,2)};
 for(unsigned i=0;i<sizeof(buttons)/sizeof(buttons[0]);i++){
  lv_obj_set_style_bg_color(buttons[i],lv_color_hex(yellow),0);
  lv_obj_set_style_bg_color(buttons[i],lv_color_hex(teal),LV_STATE_PRESSED);
  lv_obj_set_style_text_color(lv_obj_get_child(buttons[i],0),lv_color_hex(bg),0);
 }
 if(!lib&&!shutting_down)lifecycle_screen(false);
}
