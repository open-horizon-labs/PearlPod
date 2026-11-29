"""Compile production selection/seek/command routines with silent hardware seams."""
from pathlib import Path
import subprocess,tempfile,os
root=Path(__file__).resolve().parents[1]
s=(root/'main/audio.c').read_text()
save=s[s.index('static bool save(void)'):s.index('/* Select/resume')]
a=s[s.index('static void select_position('):s.index('static void preference_task(')]
b=s[s.index('static void command_apply('):s.index('static bool service(')]
code=r'''
#include "media.h"
#include "playback_speed.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define portMAX_DELAY 0
#define ESP_OK 0
typedef int esp_err_t;
static pearl_library *library,*pending_library;
static pearl_state state;
static int active_collection=-1,collection_position,playback_epoch,prefs_lock=1,prefs;
static int persisted_track=-2,persisted_volume=-2,persisted_speed=-2,saved_speed;
static bool detached,detach_signaled,stopping,prefs_open,save_ok=true,missing_part;
static char saved_selection[PEARL_PATH];
typedef struct{int kind,value,position;}command;
enum{PLAY,TOGGLE,STEP,VOLUME,STOP,COLLECTION,DETACH,ATTACH,SEEK,SEEK_TO,CHAPTER,SPEED,BUTTON_VOLUME};
static pearl_state pearl_audio_state(void){return state;}
static void publish(pearl_state s){state=s;}
static void error(const char *message){state.paused=true;snprintf(state.error,sizeof(state.error),"%s",message);}
static void xSemaphoreTake(int a,int b){(void)a;(void)b;}
static void xSemaphoreGive(int a){(void)a;}
static int nvs_set_i32(int a,const char*b,int32_t c){(void)a;if(!strcmp(b,"speed"))saved_speed=c;return ESP_OK;}
static int nvs_commit(int a){(void)a;return ESP_OK;}
static int nvs_set_str(int a,const char*b,const char*c){
    (void)a;assert(!strcmp(b,"track")&&strlen(c)<sizeof(saved_selection));
    strcpy(saved_selection,c);return ESP_OK;
}
static int nvs_get_str(int a,const char*b,char*c,size_t*d){
    (void)a;assert(!strcmp(b,"track"));
    if(!saved_selection[0]||strlen(saved_selection)>=*d)return -1;
    strcpy(c,saved_selection);return ESP_OK;
}
static media_item items[2];static media_segment parts[2];static media_representation rep;
static media_progress saved[2]={{.position_ms=75000},{.position_ms=23000}};
const media_item *pearl_media_item(const pearl_library*l,int t){return t>=0&&(unsigned)t<l->track_count?l->tracks[t].media:NULL;}
bool pearl_media_progress_load(const pearl_library*l,int t,media_progress*out){const media_item*i=pearl_media_item(l,t);if(!i)return false;*out=saved[i==&items[1]];return true;}
bool pearl_media_progress_save(const pearl_library*l,int t,uint32_t p,bool c){(void)l;(void)t;(void)p;(void)c;return save_ok;}
uint32_t pearl_media_start(const pearl_library*l,int t){return t==1&&pearl_media_item(l,t)==&items[0]?60000:0;}
int pearl_media_locate(const pearl_library*l,int t,uint32_t p,uint32_t*out){(void)l;const media_item*i=pearl_media_item(l,t);if(i==&items[0]){if(missing_part&&p>=60000)return -1;*out=p>=60000?p-60000:p;return p>=60000?1:0;}*out=p;return t;}
'''
# player.h declares pearl_audio_state externally; retain matching external linkage.
code=code.replace('static pearl_state pearl_audio_state','pearl_state pearl_audio_state')
code+=save+a+b+r'''
int main(void){pearl_track tracks[5]={0};pearl_library l={.tracks=tracks,.track_count=5};library=&l;items[0].kind=MEDIA_AUDIOBOOK;items[0].duration_ms=120000;items[1].kind=MEDIA_PODCAST;items[1].duration_ms=90000;media_chapter chapter={.start_ms=70000};items[0].chapters=&chapter;items[0].chapter_count=1;tracks[0].media=tracks[1].media=&items[0];tracks[1].media_segment=1;tracks[2].media=&items[1];tracks[3].media_owned=true;
 state=(pearl_state){.track=-1,.paused=true};select_position(&state,0,true,false);assert(state.track==1&&state.milliseconds==75000&&state.paused&&state.spoken);
 const char *book_key=":item:bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
 strcpy(items[0].id,book_key+6);
 tracks[0].path="/music/old-edition-part-one.mp3";
 tracks[1].path="/music/old-edition-part-two.mp3";
 tracks[2].path="/music/podcast.mp3";
 tracks[4].path="/music/song.mp3";
 prefs_open=true;
 assert(save()&&!strcmp(saved_selection,book_key));
 tracks[0].path="/music/new-edition-part-one.mp3";
 tracks[1].path="/music/new-edition-part-two.mp3";
 pending_library=&l;
 command_apply((command){.kind=ATTACH});
 assert(state.track==1&&state.milliseconds==75000&&state.paused&&state.spoken);
 int epoch=playback_epoch;
 command_apply((command){.kind=SPEED,.value=150});
 assert(state.speed_percent==150&&saved_speed==150&&playback_epoch==epoch+1);
 assert(state.milliseconds==75000&&state.track==1&&state.paused);
 command_apply((command){.kind=SPEED,.value=222});
 assert(state.speed_percent==150&&playback_epoch==epoch+1);
 strcpy(saved_selection,tracks[2].path);
 command_apply((command){.kind=ATTACH});
 assert(state.track==2&&state.milliseconds==23000&&state.paused&&state.spoken);
 strcpy(saved_selection,tracks[4].path);
 command_apply((command){.kind=ATTACH});
 assert(state.track==4&&!state.spoken&&state.paused);
 command_apply((command){.kind=SPEED,.value=200});
 assert(state.speed_percent==150&&saved_speed==150);
 assert(save()&&!strcmp(saved_selection,tracks[4].path));
 strcpy(saved_selection,"/music/missing.mp3");
 command_apply((command){.kind=ATTACH});
 assert(state.track<0&&state.paused);
 missing_part=true;select_position(&state,0,true,true);assert(state.track<0&&state.paused&&strstr(state.error,"not on the card"));command_apply((command){.kind=TOGGLE});assert(state.track<0&&state.paused);missing_part=false;command_apply((command){.kind=PLAY,.value=2});assert(state.track==2&&state.milliseconds==23000&&!state.paused);
 command_apply((command){.kind=PLAY,.value=0});assert(state.track==1&&state.milliseconds==75000);
 state.paused=true;command_apply((command){.kind=SEEK,.value=-30});assert(state.track==0&&state.milliseconds==45000&&state.paused);
 command_apply((command){.kind=CHAPTER,.value=0});assert(state.track==1&&state.milliseconds==70000&&state.paused);
 command_apply((command){.kind=SEEK_TO,.value=120000});assert(state.completed&&state.paused);
 command_apply((command){.kind=TOGGLE});assert(state.track==0&&!state.completed&&!state.paused&&!state.milliseconds);
 command_apply((command){.kind=PLAY,.value=4});assert(!state.spoken&&!state.milliseconds);
 command_apply((command){.kind=PLAY,.value=3});assert(state.track==4);
 state.track=-1;state.paused=true;command_apply((command){.kind=TOGGLE});assert(state.track>=0&&state.track!=3);
 state.volume=65;command_apply((command){.kind=VOLUME,.value=35});assert(state.volume==100);
 command_apply((command){.kind=VOLUME,.value=2});assert(state.volume==100&&!state.volume_feedback);
 command_apply((command){.kind=BUTTON_VOLUME,.value=2});assert(state.volume==100&&state.volume_feedback==1&&state.volume_direction==1);
 command_apply((command){.kind=BUTTON_VOLUME,.value=-2});assert(state.volume==98&&state.volume_feedback==2&&state.volume_direction==-1);
 state.volume=100;
 command_apply((command){.kind=VOLUME,.value=-102});assert(state.volume==0);
 save_ok=false;int track=state.track;command_apply((command){.kind=PLAY,.value=2});assert(state.track==track);
 puts("Production commands: paused restore after rendition changes and from legacy paths, per-item resume, music fresh, split seek, chapters, completion restart, orphan rejection, failed-save guard pass");}
'''
# Library functions are linked as actual code; unrelated overlay dependency uses real shared objects.
with tempfile.TemporaryDirectory(prefix='pearl-media-command.') as d:
 p=Path(d)/'commands.c';p.write_text(code)
 shared=root/'shared/embedded-services/components'
 env=os.environ.copy();env['C_INCLUDE_PATH']=str(shared/'media_library/include')+':'+str(shared/'device_input/include')+':'+str(Path(os.environ['IDF_PATH'])/'components/json/cJSON')
 subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-variable','-fsanitize=address,undefined','-ffunction-sections','-fdata-sections','-I',str(root/'main'),str(p),str(root/'main/library.c'),str(shared/'device_input/device_input.c'),str(shared/'media_library/media_library.c'),'-Wl,--gc-sections','-o',d+'/test'],env=env,check=True)
 subprocess.run([d+'/test'],check=True)
