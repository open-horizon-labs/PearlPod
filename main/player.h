#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "audio_volume.h"
#include "media_library.h"
#define PEARL_PATH 512
#define PEARL_NAME 160
#define PEARL_ART_SIZE 240

typedef struct {char *path,*title,*artist,*lyrics,*genre;unsigned album,track_number,disc_number;const media_item *media;unsigned media_segment;bool media_owned;} pearl_track;
typedef struct {char *path,*title,*artist,*art;unsigned first,count;} pearl_album;
typedef enum {PEARL_ALBUMS,PEARL_ARTISTS,PEARL_FOLDERS,PEARL_PLAYLISTS,PEARL_PODCASTS,PEARL_AUDIOBOOKS} pearl_view;
typedef struct {char *title,*path;unsigned *tracks,count,capacity;pearl_view kind;} pearl_collection;
typedef struct {pearl_track *tracks;pearl_album *albums;pearl_collection *collections;unsigned track_count,album_count,collection_count,track_capacity,album_capacity,collection_capacity,skipped;bool truncated;char *root;media_catalog *media_catalog; bool media_recovered;} pearl_library;
int pearl_collection_step(const pearl_library *lib,int collection,int position,int direction);
int pearl_library_scan(pearl_library *lib,const char *root);
void pearl_library_free(pearl_library *lib);
bool pearl_track_playable(const pearl_library *lib,int track);
int pearl_next(const pearl_library *lib,int current,int direction);
int pearl_volume(int current,int delta,int ceiling);

#include "device_input.h"
enum { PEARL_BUTTON_HOLD_MS = 1800 };
typedef device_gesture pearl_button;
typedef enum { BUTTON_NONE,BUTTON_SHORT,BUTTON_LONG } pearl_button_event;
pearl_button_event pearl_button_update(pearl_button *b,bool pressed,uint32_t now);

typedef struct { int track,volume,speed_percent; bool paused,ready,completed,seeking,spoken; uint32_t seconds,milliseconds,duration_ms,volume_feedback; int volume_direction; char error[120]; } pearl_state;
void pearl_audio_start(pearl_library *lib);
void pearl_audio_play(int track);
void pearl_audio_play_collection(int collection,int position);
void pearl_library_rescan(void);
void pearl_library_rescan_after_sync(void);
bool pearl_library_changing(void);
bool pearl_library_remove(unsigned track);
bool pearl_library_lock(void);
void pearl_library_unlock(void);
void pearl_ui_scanning(void);
void pearl_ui_removing(void);
bool pearl_audio_detach(void);
bool pearl_audio_release_for_sync(void);
bool pearl_audio_restore_from_sync(void);
void pearl_audio_attach(pearl_library *lib);
void pearl_audio_toggle(void);
void pearl_audio_step(int delta);
void pearl_audio_volume(int delta);
void pearl_audio_button_volume(int delta);
void pearl_audio_seek(int seconds);
void pearl_audio_seek_to(uint32_t milliseconds);
void pearl_audio_chapter(unsigned chapter);
void pearl_audio_speed(int percent);
void pearl_audio_shutdown(void);
pearl_state pearl_audio_state(void);
void pearl_ui_start(void);
void pearl_ui_ready(pearl_library *lib,const char *error);

void pearl_ui_power(bool asleep);
// Called with the LVGL lock held. Cancel restores the current library view.
void pearl_ui_shutdown_begin(void);
void pearl_ui_shutdown_cancel(const char *reason);

void pearl_ui_theme_ready(void);
void pearl_ui_battery_update(unsigned millivolts,bool usb_host);

void pearl_library_index_refresh(void);
