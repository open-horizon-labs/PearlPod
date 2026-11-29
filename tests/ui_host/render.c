#include <assert.h>
#include "../../main/ui.c"
static pearl_state state={.ready=true,.track=0,.volume=30,.speed_percent=100,.seconds=83};
static bool removal_accepted;
static unsigned removal_requested;
pearl_state pearl_audio_state(void){return state;}
void pearl_audio_play(int n){state.track=n;state.paused=false;}
void pearl_library_rescan(void){}
bool pearl_library_remove(unsigned track){removal_requested=track+1;return removal_accepted;}
void pearl_audio_play_collection(int collection,int position){state.track=lib->collections[collection].tracks[position];state.paused=false;}
void pearl_audio_toggle(void){state.paused=!state.paused;}
void pearl_audio_seek(int d){state.milliseconds+=(int32_t)d*1000;state.seconds=state.milliseconds/1000;}
void pearl_audio_seek_to(uint32_t ms){state.milliseconds=ms;state.seconds=ms/1000;}
void pearl_audio_speed(int percent){assert(state.spoken);state.speed_percent=percent;}
void pearl_audio_chapter(unsigned n){const media_item *i=pearl_media_item(lib,state.track);assert(i&&n<i->chapter_count);pearl_audio_seek_to(i->chapters[n].start_ms);}
void pearl_audio_step(int d){state.track=pearl_next(lib,state.track,d);}
static uint8_t framebuffer[460*460*3];
static void flush(lv_disp_drv_t *d,const lv_area_t *a,lv_color_t *pixels){for(int y=a->y1;y<=a->y2;y++)for(int x=a->x1;x<=a->x2;x++){lv_color32_t c={.full=lv_color_to32(*pixels++)};if(x>=0&&x<460&&y>=0&&y<460){size_t i=(y*460+x)*3;framebuffer[i]=c.ch.red;framebuffer[i+1]=c.ch.green;framebuffer[i+2]=c.ch.blue;}}lv_disp_flush_ready(d);}
static void work(void){tick(NULL);art_request request;while(xQueueReceive(art_requests,&request,0)){art_result result={load_art(&request),request.generation,request.slot};assert(xQueueSend(art_results,&result,0));}tick(NULL);}
static lv_indev_data_t touch;
static void read_touch(lv_indev_drv_t *drv,lv_indev_data_t *data){*data=touch;}
static void frame(int x,int y,bool pressed){touch.point.x=x;touch.point.y=y;touch.state=pressed?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;lv_tick_inc(40);lv_timer_handler();}
static void tap(int x,int y){frame(x,y,true);frame(x,y,false);frame(x,y,false);}
static void swipe(int x1,int y1,int x2,int y2){frame(x1,y1,true);for(int i=1;i<=5;i++)frame(x1+(x2-x1)*i/5,y1+(y2-y1)*i/5,true);frame(x2,y2,false);frame(x2,y2,false);}
static void capture(const char *path){work();lv_refr_now(NULL);FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n460 460\n255\n");fwrite(framebuffer,1,sizeof(framebuffer),f);fclose(f);}
int main(int argc,char **argv){assert(argc==2);lv_init();static lv_color_t draw[460*80];static lv_disp_draw_buf_t buf;lv_disp_draw_buf_init(&buf,draw,NULL,460*80);static lv_disp_drv_t drv;lv_disp_drv_init(&drv);drv.hor_res=drv.ver_res=460;drv.draw_buf=&buf;drv.flush_cb=flush;lv_disp_drv_register(&drv);static lv_indev_drv_t input;lv_indev_drv_init(&input);input.type=LV_INDEV_TYPE_POINTER;input.read_cb=read_touch;lv_indev_drv_register(&input);
 static pearl_album albums[3];static pearl_track tracks[70];static pearl_library library={.albums=albums,.tracks=tracks,.album_count=3,.track_count=70};
 const char *names[]={"Hero training mix","After-school adventures","Quiet night soundtracks"};for(int i=0;i<3;i++){albums[i].title=strdup(names[i]);albums[i].artist=strdup("Listener");albums[i].path=strdup("");albums[i].art=strdup(i?"":"");albums[i].first=i?68+i-1:0;albums[i].count=i?1:68;}
 for(int i=0;i<70;i++){char text[PEARL_NAME];snprintf(text,sizeof(text),"%02d  %s",i+1,i?"A song for the way home":"You Say Run - Sample soundtrack");tracks[i].title=strdup(text);tracks[i].path=strdup("");tracks[i].artist=strdup("Listener");tracks[i].album=i<68?0:i-67;}
 if(getenv("PEARL_PUBLIC_FIXTURES")){const char *public_names[]={"Songs for the journey","After the rain","Evening light"};for(int i=0;i<3;i++){free(albums[i].title);albums[i].title=strdup(public_names[i]);free(albums[i].artist);albums[i].artist=strdup("Sample Artist");free(albums[i].art);albums[i].art=strdup("");}for(int i=0;i<70;i++){free(tracks[i].title);tracks[i].title=strdup(i?"A song for the way home":"01 First light");free(tracks[i].artist);tracks[i].artist=strdup("Sample Artist");}}
 static pearl_collection collections[5];library.collections=collections;library.collection_count=3;for(int i=0;i<3;i++){collections[i].title=albums[i].title;collections[i].path=albums[i].path;collections[i].kind=PEARL_ALBUMS;collections[i].count=albums[i].count;collections[i].tracks=calloc(collections[i].count,sizeof(unsigned));for(unsigned j=0;j<collections[i].count;j++)collections[i].tracks[j]=albums[i].first+j;}
 pearl_ui_start();char path[512];snprintf(path,sizeof(path),"%s/boot.ppm",argv[1]);capture(path);
 assert(!lib&&!shutting_down&&!art_requests->count);assert(!strcmp(lv_label_get_text(heading),"Hello!"));assert(lv_obj_has_flag(nav,LV_OBJ_FLAG_HIDDEN));tap(340,420);assert(page==-2&&!lib);
 pearl_ui_ready(&library,"");assert(page==-1&&view==PEARL_ALBUMS&&!strcmp(lv_label_get_text(heading),"Music")&&!lv_obj_has_flag(nav,LV_OBJ_FLAG_HIDDEN));snprintf(path,sizeof(path),"%s/browse.ppm",argv[1]);capture(path);page=0;render();snprintf(path,sizeof(path),"%s/tracks.ppm",argv[1]);capture(path);page=-3;render();snprintf(path,sizeof(path),"%s/playing.ppm",argv[1]);capture(path);
 assert(lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_battery_update(3800,false);assert(!lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN));
 assert(lv_obj_get_style_bg_opa(battery_bars[2],0)==LV_OPA_COVER&&lv_obj_get_style_bg_opa(battery_bars[3],0)==LV_OPA_20);
 lv_obj_update_layout(lv_scr_act());assert(lv_obj_get_y(battery)+lv_obj_get_height(battery)<lv_obj_get_y(body));
 snprintf(path,sizeof(path),"%s/battery.ppm",argv[1]);capture(path);
 pearl_ui_battery_update(3500,false);assert(lv_obj_get_style_bg_opa(battery_bars[1],0)==LV_OPA_20);
 pearl_ui_power(true);assert(lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_power(false);assert(!lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_battery_update(3800,true);
 assert(!lv_obj_has_flag(battery_usb,LV_OBJ_FLAG_HIDDEN)&&!lv_obj_has_flag(battery_gauge,LV_OBJ_FLAG_HIDDEN));
 snprintf(path,sizeof(path),"%s/battery-usb.ppm",argv[1]);capture(path);
 lv_obj_update_layout(lv_scr_act());
 assert(lv_obj_get_x(battery)+lv_obj_get_width(battery)==442);
 assert(lv_obj_get_y(battery)>lv_obj_get_y(volume_label)+lv_obj_get_height(volume_label));
 page=0;render();lv_obj_update_layout(lv_scr_act());
 assert(!lv_obj_has_flag(page_prev,LV_OBJ_FLAG_HIDDEN));
 assert(lv_obj_get_x(battery)+lv_obj_get_width(battery)<lv_obj_get_x(page_prev));
 snprintf(path,sizeof(path),"%s/battery-page-controls.ppm",argv[1]);capture(path);
 lv_tick_inc(BATTERY_PEEK_MS+150);tick(NULL);
 assert(!lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN)&&lv_obj_has_flag(battery_gauge,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_battery_update(3790,true);render();
 assert(!lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN)&&!lv_obj_has_flag(battery_usb,LV_OBJ_FLAG_HIDDEN));
 assert(lv_obj_has_flag(battery_gauge,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_battery_update(3800,false);assert(lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_battery_update(0,true);assert(!lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN)&&lv_obj_has_flag(battery_gauge,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_battery_update(0,false);assert(lv_obj_has_flag(battery,LV_OBJ_FLAG_HIDDEN));
 page=-4;render();snprintf(path,sizeof(path),"%s/library.ppm",argv[1]);capture(path);
 host_sync_view=(pearl_sync_view){.title="WiFi setup needed",.context="Connect this player to your home WiFi, then start sync.",.needs_wifi=true};
 page=-7;render();tick(NULL);lv_obj_update_layout(body);
 assert(!host_wifi_setup_requests&&!strcmp(lv_label_get_text(lv_obj_get_child(sync_action,0)),"Set up WiFi"));
 snprintf(path,sizeof(path),"%s/sync-wifi-setup.ppm",argv[1]);capture(path);
 tap(200,328);assert(page==-5&&host_wifi_setup_requests==1);
 host_sync_view=(pearl_sync_view){.title="Ready to sync",.detail="Bring your playlists along",.context="Add PP: playlists in Plex. Keep the library computer running. Pause music before starting."};
 page=-7;render();snprintf(path,sizeof(path),"%s/sync.ppm",argv[1]);capture(path);assert(sync_info&&sync_action);lv_obj_update_layout(lv_scr_act());assert(lv_obj_get_y(sync_action)+lv_obj_get_height(sync_action)<=304);assert(lv_obj_has_flag(sync_bar,LV_OBJ_FLAG_HIDDEN));
 host_sync_view=(pearl_sync_view){.title="After-school adventures",.detail="You Say Run",.context="Yuki Hayashi / Sample soundtrack",.count="Overall: 12 of 48 songs",.timing="Whole sync: about 3 min left",.percent=36,.determinate=true,.busy=true,.playlists_ready=1};
 snprintf(path,sizeof(path),"%s/sync-receiving.ppm",argv[1]);capture(path);assert(!strcmp(lv_label_get_text(lv_obj_get_child(sync_action,0)),"Cancel sync"));assert(lv_bar_get_value(sync_bar)==36);assert(!strcmp(lv_label_get_text(sync_info),"After-school adventures"));assert(!strcmp(lv_label_get_text(sync_timing),"Whole sync: about 3 min left"));
 strcpy(host_sync_view.timing,"Waiting for the computer...");snprintf(path,sizeof(path),"%s/sync-stalled.ppm",argv[1]);capture(path);
 host_sync_view=(pearl_sync_view){.title="Getting your playlists",.detail="Checking what has changed",.context="The computer is preparing your music.",.timing="Waiting for the library computer",.busy=true};snprintf(path,sizeof(path),"%s/sync-waiting.ppm",argv[1]);capture(path);assert(lv_obj_has_flag(sync_bar,LV_OBJ_FLAG_HIDDEN));
 host_sync_view=(pearl_sync_view){.title="Connection lost",.context="Completed songs are kept. Start sync to continue.",.playlists_ready=1};snprintf(path,sizeof(path),"%s/sync-error.ppm",argv[1]);capture(path);
 host_sync_view=(pearl_sync_view){.title="Your music is ready!",.detail="Your playlists are up to date",.context="Open Playlists to listen. WiFi is turning off.",.determinate=true,.percent=100,.complete=true,.playlists_ready=2};snprintf(path,sizeof(path),"%s/sync-success.ppm",argv[1]);capture(path);assert(!strcmp(lv_label_get_text(lv_obj_get_child(sync_action,0)),"Open library"));tap(200,328);assert(page==-4);
 page=-7;render();host_sync_view=(pearl_sync_view){.title="A very long playlist title for the whole journey after school",.detail="A very long song title that needs room to scroll and remain legible",.context="An artist with a long name / An album with a longer name",.count="Overall: 148 of 1480 songs",.timing="Estimating time left...",.percent=12,.determinate=true,.busy=true};snprintf(path,sizeof(path),"%s/sync-long.ppm",argv[1]);capture(path);assert(lv_obj_get_y(sync_context)+lv_obj_get_height(sync_context)<=lv_obj_get_y(sync_count));assert(lv_obj_get_y(sync_timing)+lv_obj_get_height(sync_timing)<=lv_obj_get_y(sync_action));
 host_sync_view=(pearl_sync_view){0};view=PEARL_ALBUMS;rebuild_browse();page=-5;render();snprintf(path,sizeof(path),"%s/wifi.ppm",argv[1]);capture(path);assert(network_info);page=-3;render();
 state.paused=true;snprintf(path,sizeof(path),"%s/paused.ppm",argv[1]);capture(path);
 strcpy(state.error,"Cannot play this file. Choose another track.");snprintf(path,sizeof(path),"%s/error.ppm",argv[1]);capture(path);state.error[0]=0;
 unsigned prior_generation=art_generation;state.track=1;tick(NULL);assert(art_generation!=prior_generation);uint8_t *stale=malloc(PEARL_ART_SIZE*PEARL_ART_SIZE*2);art_result old={stale,prior_generation,-1};assert(xQueueSend(art_results,&old,0));tick(NULL);assert(!art_pixels);state.track=0;tick(NULL);
 page=-1;render();lv_obj_update_layout(lv_scr_act());tap(180,100);assert(page==0);state.paused=true;lv_tick_inc(300000);lv_timer_handler();assert(page==0);int selected=state.track;swipe(330,190,90,190);assert(page==0&&track_offset==32&&state.track==selected);swipe(90,190,330,190);assert(page==-1&&state.track==selected);
 page=0;track_offset=0;render();lv_obj_update_layout(lv_scr_act());swipe(200,300,200,120);assert(page==0&&state.track==selected);int position=lv_obj_get_scroll_y(body);assert(position>0);navigate(-3);navigate(0);assert(lv_obj_get_scroll_y(body)==position);
 pearl_ui_power(true);assert(power_asleep&&!art_pixels);for(unsigned i=0;i<ALBUM_PAGE;i++)assert(!thumb_pixels[i]);tick(NULL);assert(page==0);pearl_ui_power(false);assert(!power_asleep&&page==0&&lv_obj_get_scroll_y(body)==position);
 navigate(-3);tick(NULL);tap(210,412);assert(!state.paused);FILE *lyric_fixture=fopen("/tmp/pearl-ui-fixture.lrc","wb");assert(lyric_fixture);fputs("[00:01.000]A little music for the road\n[00:02.000]Your next adventure starts here\n[00:03.000]Keep your favorite songs close\n",lyric_fixture);fclose(lyric_fixture);tracks[state.track].lyrics=strdup("/tmp/pearl-ui-fixture.lrc");state.milliseconds=2200;page=-3;render();work();assert(!lv_obj_has_flag(lyrics_button,LV_OBJ_FLAG_HIDDEN));lv_obj_update_layout(lv_scr_act());tap(55,86);assert(page==-6);work();assert(lyrics.timed&&lyric_index==1);assert(!strcmp(lv_label_get_text(lyric_lines[1]),"Your next adventure starts here"));snprintf(path,sizeof(path),"%s/lyrics.ppm",argv[1]);capture(path);lyric_move(-1);tick(NULL);assert(!lyric_follow&&lyric_index==0);follow_lyrics(NULL);tick(NULL);assert(lyric_follow&&lyric_index==1);state.paused=true;tick(NULL);assert(lyric_index==1);state.track=0;tick(NULL);assert(lyric_track==0);pearl_ui_power(true);assert(!lyrics.text);pearl_ui_power(false);remove("/tmp/pearl-ui-fixture.lrc");
 navigate(0);lv_obj_update_layout(body);lv_obj_scroll_to_y(body,120,LV_ANIM_OFF);position=lv_obj_get_scroll_y(body);assert(position>0);
 prior_generation=art_generation;pearl_ui_shutdown_begin();assert(shutting_down&&!art_requests->count&&!art_pixels);snprintf(path,sizeof(path),"%s/shutdown.ppm",argv[1]);capture(path);
 lv_obj_t *hidden[]={nav,transport,back,page_prev,page_next,time_label,volume_label,hint};for(unsigned i=0;i<sizeof(hidden)/sizeof(hidden[0]);i++)assert(lv_obj_has_flag(hidden[i],LV_OBJ_FLAG_HIDDEN));
 // A late artwork response, old control locations and a swipe cannot replace farewell.
 old=(art_result){malloc(PEARL_ART_SIZE*PEARL_ART_SIZE*2),prior_generation,-1};assert(xQueueSend(art_results,&old,0));tick(NULL);assert(!art_results->count&&!art_pixels);selected=state.track;bool paused=state.paused;
 tap(200,420);tap(200,180);swipe(90,190,330,190);assert(shutting_down&&page==0&&state.track==selected&&state.paused==paused);assert(!strcmp(lv_label_get_text(heading),"See you soon!"));
 pearl_ui_shutdown_begin();pearl_ui_shutdown_cancel("Card busy. Hold again to turn off.");assert(!shutting_down&&page==0&&lv_obj_get_scroll_y(body)==position);assert(!strcmp(lv_label_get_text(status),"Card busy. Hold again to turn off."));
 snprintf(path,sizeof(path),"%s/shutdown-retry.ppm",argv[1]);capture(path);
 // Sync completion can initiate a rescan while shutdown waits. Keep farewell
 // visible until either sleep succeeds or cancellation restores the new library.
 pearl_ui_shutdown_begin();pearl_ui_scanning();pearl_ui_ready(&library,"");tick(NULL);lv_obj_update_layout(lv_scr_act());assert(shutting_down&&!strcmp(lv_label_get_text(heading),"See you soon!"));assert(lv_obj_has_flag(nav,LV_OBJ_FLAG_HIDDEN));
 pearl_ui_shutdown_cancel("Scanning card. Hold again when ready.");assert(!shutting_down&&page==-1&&!lv_obj_has_flag(nav,LV_OBJ_FLAG_HIDDEN));
 // Spoken controls render through production LVGL and preserve paused seeking.
 static media_chapter chapters[2]={{.title="Arrival",.start_ms=0,.end_ms=70000},{.title="Home",.start_ms=70000,.end_ms=120000}};
 static media_item book={.title="A journey home",.artist="A reader",.kind=MEDIA_AUDIOBOOK,.duration_ms=120000,.chapter_count=2,.chapters=chapters};
 lv_label_set_text(status,"");tracks[0].media=&book;state.error[0]=0;state.track=0;
 static unsigned book_tracks[]={0},podcast_tracks[]={1};static media_item episode={.title="An episode for the journey",.kind=MEDIA_PODCAST,.duration_ms=90000};tracks[1].media=&episode;
 collections[3]=(pearl_collection){.title="A journey home",.path="media:book",.kind=PEARL_AUDIOBOOKS,.count=1,.tracks=book_tracks};collections[4]=(pearl_collection){.title="Stories on the road",.path="media:show",.kind=PEARL_PODCASTS,.count=1,.tracks=podcast_tracks};library.collection_count=5;pearl_ui_ready(&library,"");
 assert(page==-4);lv_obj_update_layout(lv_scr_act());tap(200,145);assert(page==-1&&view==PEARL_AUDIOBOOKS&&browse_count==1);
 // Exercise each combination, leaving empty groups behind as real removals can.
 const pearl_view primary[]={PEARL_ALBUMS,PEARL_AUDIOBOOKS,PEARL_PODCASTS};
 pearl_collection options[]={collections[0],collections[3],collections[4],{.kind=PEARL_PLAYLISTS}};
 pearl_library available=library;available.collections=options;available.collection_count=4;
 for(unsigned mask=0;mask<8;mask++){
   unsigned count=0;
   for(unsigned i=0;i<3;i++){options[i].count=(mask>>i)&1u;count+=options[i].count;}
   pearl_ui_ready(&available,"");
   assert(page==(count==1?-1:-4));
   if(count==1){
     assert(browse_count==1);
     unsigned i=mask==1?0:mask==2?1:2;
     assert(view==primary[i]&&!strcmp(lv_label_get_text(heading),view_names[primary[i]]));
     if(mask==4){snprintf(path,sizeof(path),"%s/podcasts-only-startup.ppm",argv[1]);capture(path);}
     tap(45,30);assert(page==-4);
   }
   lv_obj_update_layout(lv_scr_act());
   assert(lv_obj_has_flag(back,LV_OBJ_FLAG_HIDDEN));
   assert(lv_obj_get_child_cnt(body)==count+3);
   unsigned row_index=0;
   for(unsigned i=0;i<3;i++)if(mask&(1u<<i)){
     assert(!strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(body,row_index),0)),view_names[primary[i]]));
     row_index++;
   }
   assert(!strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(body,count),0)),"Rescan card"));
   if(mask==6){
     snprintf(path,sizeof(path),"%s/spoken-library-startup.ppm",argv[1]);capture(path);
     tap(200,145);assert(page==-1&&view==PEARL_PODCASTS);
   }
   tap(100,420);assert(page==(count==1?-1:-4));
 }
 pearl_ui_ready(&library,"");

 pearl_library books_only=library;books_only.collections=&collections[3];books_only.collection_count=1;
 pearl_ui_ready(&books_only,"");assert(page==-1&&view==PEARL_AUDIOBOOKS&&browse_count==1);
 snprintf(path,sizeof(path),"%s/books-only-startup.ppm",argv[1]);capture(path);
 tap(200,115);assert(page==0&&state.track==0&&state.paused);
 pearl_ui_ready(&library,"");
 view=PEARL_AUDIOBOOKS;rebuild_browse();page=-1;render();snprintf(path,sizeof(path),"%s/audiobooks.ppm",argv[1]);capture(path);assert(browse_count==1);page=3;render();snprintf(path,sizeof(path),"%s/audiobook-items.ppm",argv[1]);capture(path);
 state.paused=true;tap(320,94);assert(choosing_removal);tap(190,170);
 assert(page==-9&&removal_track==0&&state.paused&&!removal_requested);
 snprintf(path,sizeof(path),"%s/remove-confirm.ppm",argv[1]);capture(path);
 tap(140,309);assert(page==3&&choosing_removal&&!removal_requested);
 tap(200,94);assert(!choosing_removal);
 view=PEARL_PODCASTS;rebuild_browse();page=-1;render();snprintf(path,sizeof(path),"%s/podcasts.ppm",argv[1]);capture(path);assert(browse_count==1);page=4;render();snprintf(path,sizeof(path),"%s/podcast-episodes.ppm",argv[1]);capture(path);
 tap(320,94);tap(190,170);assert(page==-9&&removal_track==1&&state.paused);
 tap(310,309);assert(removal_requested==2&&strstr(lv_label_get_text(removal_error),"Card busy"));
 removal_accepted=true;tap(310,309);assert(lv_obj_has_state(removal_cancel,LV_STATE_DISABLED));
 tap(140,309);assert(page==-9);pearl_ui_removing();assert(!lib);pearl_ui_ready(&library,"");
 state.error[0]=0;state.track=0;state.spoken=true;state.paused=true;state.duration_ms=120000;state.milliseconds=75000;state.seconds=75;page=-3;render();
 snprintf(path,sizeof(path),"%s/audiobook-paused.ppm",argv[1]);capture(path);assert(spoken_time&&spoken_bar);assert(strstr(lv_label_get_text(spoken_time),"1:15"));assert(lv_bar_get_value(spoken_bar)==625);
 tap(352,120);assert(page==-10);tap(317,205);tick(NULL);
 assert(state.speed_percent==110&&state.milliseconds==75000&&state.paused);
 snprintf(path,sizeof(path),"%s/audiobook-speed.ppm",argv[1]);capture(path);
 tap(45,30);assert(page==-3&&speed_value&&!strcmp(lv_label_get_text(speed_value),"1.10x"));
 tap(380,410);assert(state.paused&&state.milliseconds==105000);tap(75,410);assert(state.paused&&state.milliseconds==75000);
 tap(110,328);assert(page==-8);snprintf(path,sizeof(path),"%s/chapters.ppm",argv[1]);capture(path);tap(170,160);assert(state.paused&&state.milliseconds==70000&&page==-3);
 state.completed=true;state.milliseconds=120000;snprintf(path,sizeof(path),"%s/audiobook-finished.ppm",argv[1]);capture(path);assert(strstr(lv_label_get_text(spoken_time),"Finished"));
 state.spoken=false;state.completed=false;tracks[0].media=NULL;tracks[1].media=NULL;library.collection_count=3;view=PEARL_ALBUMS;rebuild_browse();
 // Empty/missing-card startup is still navigable; it has no forced splash dwell.
 pearl_library empty={0};pearl_ui_ready(&empty,"");
 assert(page==-4&&!strcmp(lv_label_get_text(heading),"Library")&&!lv_obj_has_flag(nav,LV_OBJ_FLAG_HIDDEN));
 assert(!strcmp(lv_label_get_text(hint),"No media on this card."));
 snprintf(path,sizeof(path),"%s/empty-library-startup.ppm",argv[1]);capture(path);
 state.track=-1;tap(320,420);assert(page==-3);tick(NULL);assert(!strcmp(lv_label_get_text(heading),"No selection"));
 tap(48,32);assert(page==-4);
 lv_tick_inc(500);lv_timer_handler(); // Let the Back press transition finish before inspecting theme colors.
 pearl_ui_ready(&empty,"Card not ready. Insert a FAT32 card and restart.");assert(page==-4);tick(NULL);assert(strstr(lv_label_get_text(status),"Card not ready")&&lv_obj_has_flag(hint,LV_OBJ_FLAG_HIDDEN));
 // Render both themes and both scene variants through the production lifecycle UI.
 for(unsigned seq=0;seq<4;seq++){
   reset_body();pearl_theme_load("theme-packs/Default",seq);pearl_ui_theme_ready();lifecycle_screen(false);shutting_down=true;
   assert(strstr(lv_label_get_text(heading),"Listener"));assert(lv_color_to32(lv_obj_get_style_bg_color(back,0))==lv_color_to32(lv_color_hex(pearl_theme_current()->accent)));
   snprintf(path,sizeof(path),"%s/theme-%u-welcome.ppm",argv[1],seq);capture(path);
   lifecycle_screen(true);assert(theme_image(true)==&pearl_fallback);
   pearl_theme_publish_farewell(pearl_theme_read_farewell());assert(lv_img_get_src(lv_obj_get_child(body,0))==&pearl_fallback);lifecycle_screen(true);assert(theme_image(true)!=&pearl_fallback);snprintf(path,sizeof(path),"%s/theme-%u-farewell.ppm",argv[1],seq);capture(path);
 }
 // Optional presentation captures use a caller-supplied card pack, never bundled personal assets.
 const char *preview_pack=getenv("PEARL_PREVIEW_PACK");
 if(preview_pack){
   for(unsigned seq=0;seq<4;seq++){
     reset_body();pearl_theme_load(preview_pack,seq);pearl_ui_theme_ready();
     shutting_down=true;lifecycle_screen(false);
     snprintf(path,sizeof(path),"%s/custom-%u-welcome.ppm",argv[1],seq);capture(path);
     pearl_theme_publish_farewell(pearl_theme_read_farewell());lifecycle_screen(true);
     snprintf(path,sizeof(path),"%s/custom-%u-farewell.ppm",argv[1],seq);capture(path);
     shutting_down=false;pearl_ui_ready(&library,"");view=PEARL_ALBUMS;rebuild_browse();page=-1;render();
     snprintf(path,sizeof(path),"%s/custom-%u-browse.ppm",argv[1],seq);capture(path);
     state.track=0;state.paused=false;state.seconds=83;page=-3;render();
     snprintf(path,sizeof(path),"%s/custom-%u-playing.ppm",argv[1],seq);capture(path);
     FILE *preview_lyrics=fopen("/tmp/pearl-ui-preview.lrc","wb");assert(preview_lyrics);
     fputs("[00:01.000]A little music for the road\n[00:02.000]Your next adventure starts here\n[00:03.000]Keep your favorite songs close\n",preview_lyrics);fclose(preview_lyrics);
     tracks[0].lyrics=strdup("/tmp/pearl-ui-preview.lrc");state.milliseconds=2200;page=-6;render();
     snprintf(path,sizeof(path),"%s/custom-%u-lyrics.ppm",argv[1],seq);capture(path);
     host_sync_view=(pearl_sync_view){.title="After-school adventures",.detail="First light",.context="Sample Artist / Songs for the journey",.count="Overall: 12 of 48 songs",.timing="Whole sync: about 3 min left",.percent=36,.determinate=true,.busy=true,.playlists_ready=1};
     page=-7;render();snprintf(path,sizeof(path),"%s/custom-%u-sync.ppm",argv[1],seq);capture(path);
     remove("/tmp/pearl-ui-preview.lrc");
     tracks[0].media=&book;tracks[1].media=&episode;
     library.collection_count=5;pearl_ui_ready(&library,"");
     view=PEARL_AUDIOBOOKS;rebuild_browse();page=-1;render();
     snprintf(path,sizeof(path),"%s/custom-%u-audiobooks.ppm",argv[1],seq);capture(path);
     view=PEARL_PODCASTS;rebuild_browse();page=-1;render();
     snprintf(path,sizeof(path),"%s/custom-%u-podcasts.ppm",argv[1],seq);capture(path);
     state.track=0;state.spoken=true;state.paused=true;state.speed_percent=150;
     state.duration_ms=book.duration_ms;state.milliseconds=75000;state.seconds=75;page=-3;render();
     snprintf(path,sizeof(path),"%s/custom-%u-audiobook-playing.ppm",argv[1],seq);capture(path);
     tap(352,120);assert(page==-10);
     snprintf(path,sizeof(path),"%s/custom-%u-speed.ppm",argv[1],seq);capture(path);
     state.spoken=false;tracks[0].media=NULL;tracks[1].media=NULL;library.collection_count=3;
   }
 }
 reset_body();pearl_theme_clear();
 printf("LVGL navigation, lyrics, sync states, sleep/wake, immediate boot handoff, shutdown input isolation, stale-art cleanup, rescan race and failed-shutdown recovery pass.\n");return 0;}
