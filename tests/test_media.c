#define _POSIX_C_SOURCE 200809L
#include "media.h"
#include "playlist.h"
#include "removal.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void write_text(const char *path,const char *text){FILE*f=fopen(path,"wb");assert(f);assert(fputs(text,f)>=0);assert(!fclose(f));}
static int find_track(const pearl_library *library,const char *name){
 for(unsigned i=0;i<library->track_count;i++)if(!strcmp(strrchr(library->tracks[i].path,'/')+1,name))return i;
 return -1;
}
static void removal_checks(pearl_library *library,const char *root){
 char first[PEARL_PATH],second[PEARL_PATH],song[PEARL_PATH],index[PEARL_PATH],plan[PEARL_PATH];
 snprintf(first,sizeof(first),"%s/part1.mp3",root);snprintf(second,sizeof(second),"%s/part2.mp3",root);
 snprintf(song,sizeof(song),"%s/song.mp3",root);snprintf(index,sizeof(index),"%s/.pearl/library.idx",root);
 snprintf(plan,sizeof(plan),"%s/.pearl/removal",root);

 write_text(plan,"part1.mp3\n../outside.mp3\n");
 assert(pearl_removal_pending(root)&&!pearl_removal_recover(root)&&!access(first,F_OK));
 assert(!unlink(plan));
 assert(pearl_removal_apply(library,find_track(library,"orphan.mp3"))==PEARL_REMOVE_FAILED);
 write_text(index,"cached");
 assert(pearl_removal_apply(library,find_track(library,"part1.mp3"))==PEARL_REMOVE_OK);
 assert(access(first,F_OK)&&access(second,F_OK)&&!access(song,F_OK)&&access(index,F_OK));
 assert(!pearl_removal_pending(root));
 pearl_removal_hide(library,find_track(library,"part1.mp3"));
 assert(!pearl_track_playable(library,find_track(library,"part1.mp3")));
 assert(!pearl_track_playable(library,find_track(library,"part2.mp3")));

 /* Simulate reset after the second segment was removed, before the first. */
 write_text(first,"x");write_text(plan,"part1.mp3\npart2.mp3\n");
 pearl_library_free(library);assert(!pearl_library_scan(library,root));
 assert(!pearl_track_playable(library,find_track(library,"part1.mp3")));
 assert(pearl_removal_recover(root)&&!pearl_removal_pending(root));
 assert(access(first,F_OK)&&!access(song,F_OK));
 assert(pearl_removal_apply(library,find_track(library,"song.mp3"))==PEARL_REMOVE_OK&&access(song,F_OK));

 /* Redownloaded bytes hydrate the same item and its original bookmark. */
 write_text(first,"x");write_text(second,"x");write_text(song,"x");
 pearl_library_free(library);assert(!pearl_library_scan(library,root));
 media_progress progress;
 assert(pearl_media_progress_load(library,find_track(library,"part1.mp3"),&progress)&&progress.completed);

 media_segment segment={.path="song.mp3",.duration_ms=90000};
 media_representation rendition={.codec="mp3",.count=1,.segments=&segment};
 media_item episode={.kind=MEDIA_PODCAST,.duration_ms=90000,.representation_count=1,.representations=&rendition};
 memset(episode.id,'c',64);
 int episode_track=find_track(library,"song.mp3");assert(episode_track>=0);
 library->tracks[episode_track].media=&episode;
 assert(pearl_media_progress_save(library,episode_track,12000,false));
 assert(pearl_removal_apply(library,episode_track)==PEARL_REMOVE_OK&&access(song,F_OK));
 assert(!access(first,F_OK)&&!access(second,F_OK));
 assert(pearl_media_progress_load(library,episode_track,&progress)&&progress.position_ms==12000);
 library->tracks[episode_track].media=NULL;write_text(song,"x");
 puts("Download removal: music, episode, split book, interrupted removal, and bookmarks pass");
}
int main(void){char root[]="/tmp/pearl-media-test.XXXXXX",path[512];assert(mkdtemp(root));snprintf(path,sizeof(path),"%s/.pearl",root);assert(!mkdir(path,0700));
 const char *id="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
 const char *rev="bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
 char json[8192];snprintf(json,sizeof(json),"{\"version\":1,\"revision\":\"%s\",\"items\":[{\"id\":\"%s\",\"kind\":\"audiobook\",\"source\":{\"type\":\"abs\",\"scope\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"id\":\"book\"},\"title\":\"A journey\",\"artist\":\"Reader\",\"duration_ms\":120000,\"representations\":[{\"id\":\"%s\",\"codec\":\"mp3\",\"segments\":[{\"path\":\"part1.mp3\",\"title\":\"First\",\"start_ms\":0,\"duration_ms\":60000,\"bytes\":1,\"sha256\":\"%s\"},{\"path\":\"part2.mp3\",\"title\":\"Second\",\"start_ms\":60000,\"duration_ms\":60000,\"bytes\":1,\"sha256\":\"%s\"}]}],\"chapters\":[{\"title\":\"Arrival\",\"start_ms\":0,\"end_ms\":70000},{\"title\":\"Home\",\"start_ms\":70000,\"end_ms\":120000}]}],\"collections\":[]}",rev,id,rev,rev,rev);
 snprintf(path,sizeof(path),"%s/.pearl/media-library.json",root);write_text(path,json);
 const char *files[]={"song.mp3","part1.mp3","part2.mp3","orphan.mp3"};for(unsigned n=0;n<4;n++){snprintf(path,sizeof(path),"%s/%s",root,files[n]);write_text(path,"x");}
 snprintf(path,sizeof(path),"%s/.pearl/media-owned.txt",root);write_text(path,"orphan.mp3\n");
 pearl_library lib={0};assert(!pearl_library_scan(&lib,root));assert(lib.track_count==4&&lib.media_catalog&&lib.media_catalog->item_count==1);int first=-1,second=-1,song=-1;unsigned books=0;
 for(unsigned n=0;n<lib.track_count;n++){if(strstr(lib.tracks[n].path,"part1"))first=n;if(strstr(lib.tracks[n].path,"part2"))second=n;if(strstr(lib.tracks[n].path,"song"))song=n;}
 assert(first>=0&&second>=0&&song>=0);assert(pearl_media_item(&lib,first)->kind==MEDIA_AUDIOBOOK);assert(!pearl_media_item(&lib,song));
 for(unsigned n=0;n<lib.collection_count;n++){pearl_collection*c=&lib.collections[n];if(c->kind==PEARL_AUDIOBOOKS){assert(c->count==1);books++;}else for(unsigned j=0;j<c->count;j++)assert(c->tracks[j]==(unsigned)song);}
 assert(books==1);for(unsigned n=0;n<lib.track_count;n++)if(strstr(lib.tracks[n].path,"orphan"))assert(!pearl_track_playable(&lib,n));assert(pearl_track_playable(&lib,pearl_next(&lib,-1,1)));assert(pearl_next(&lib,song,1)==song);assert(pearl_next(&lib,song,1)!=(int)(lib.track_count-1)||pearl_track_playable(&lib,lib.track_count-1));uint32_t offset;assert(pearl_media_locate(&lib,first,75000,&offset)==second&&offset==15000);assert(pearl_media_progress_save(&lib,second,75000,false));media_progress p;assert(pearl_media_progress_load(&lib,first,&p)&&p.position_ms==75000&&!p.completed);assert(pearl_media_progress_save(&lib,second,120000,true));assert(pearl_media_progress_load(&lib,first,&p)&&p.completed);
 pearl_library_free(&lib);assert(!pearl_library_scan(&lib,root));for(unsigned n=0;n<lib.track_count;n++)if(lib.tracks[n].media){assert(pearl_media_progress_load(&lib,n,&p)&&p.completed&&p.position_ms==120000);break;}
 removal_checks(&lib,root);
 pearl_library_free(&lib);snprintf(path,sizeof(path),"%s/.pearl/media-library.json.prev",root);write_text(path,json);snprintf(path,sizeof(path),"%s/.pearl/media-library.json",root);write_text(path,"broken");assert(!pearl_library_scan(&lib,root)&&lib.media_recovered&&lib.media_catalog);pearl_library_free(&lib);snprintf(path,sizeof(path),"%s/.pearl/media-library.json.prev",root);write_text(path,"broken");assert(pearl_library_scan(&lib,root)==-1&&!lib.tracks);snprintf(path,sizeof(path),"rm -rf %s",root);assert(!system(path));puts("Typed overlay: ordinary music, split-book timeline, chapter metadata, hidden orphan, durable per-item completion pass");return 0;}
