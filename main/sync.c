#include "sync.h"
#include "media_pull.h"
#include "tracer.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ftp.h"
#include "library_index.h"
#include "managed.h"
#include "mbedtls/platform_util.h"
#include "removal.h"
#include "mdns.h"
#include "network.h"
#include "nvs.h"
#include "player.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static atomic_bool busy, cancel;
static char probe_url[161];
typedef struct {
  char url[161];
  char key[385];
} sync_account;

static atomic_int stage;

extern unsigned pearl_ftp_received_bytes(void);
extern void pearl_ftp_reset_progress(void);
extern void pearl_ftp_trace(char *out,unsigned size);
static atomic_int tx_before=-1,tx_after=-1,tx_result,ps_result;
static atomic_uint loop_us,loop_max_us,loop_calls,yield_us,connect_us,discovery_us,trigger_us,marker_us,network_us;
void pearl_sync_trace(char *out,unsigned size) {
 wifi_ap_record_t ap={0};
 int radio=esp_wifi_sta_get_ap_info(&ap);
 char ftp[768];pearl_ftp_trace(ftp,sizeof(ftp));
 snprintf(out,size,"bssid=%02x:%02x:%02x:%02x:%02x:%02x rssi=%d channel=%u phy_11n=%u radio_result=%d tx_before_qdbm=%d tx_after_qdbm=%d tx_result=%d ps_result=%d connect_us=%u discovery_us=%u trigger_us=%u marker_us=%u network_us=%u loops=%u loop_us=%u loop_max_us=%u yield_us=%u %s",ap.bssid[0],ap.bssid[1],ap.bssid[2],ap.bssid[3],ap.bssid[4],ap.bssid[5],ap.rssi,ap.primary,ap.phy_11n,radio,atomic_load(&tx_before),atomic_load(&tx_after),atomic_load(&tx_result),atomic_load(&ps_result),atomic_load(&connect_us),atomic_load(&discovery_us),atomic_load(&trigger_us),atomic_load(&marker_us),atomic_load(&network_us),atomic_load(&loop_calls),atomic_load(&loop_us),atomic_load(&loop_max_us),atomic_load(&yield_us),ftp);
}
static atomic_uint elapsed, quiet, transferred;
static pearl_transfer_progress content_progress;
static atomic_bool universal_pull;
static char pull_error[160];
static portMUX_TYPE progress_lock=portMUX_INITIALIZER_UNLOCKED;
static bool content_update(const char *json) {
  pearl_transfer_info info;
  if(!pearl_progress_parse(json,&info))return false;
  taskENTER_CRITICAL(&progress_lock);
  bool ok=pearl_progress_update(&content_progress,&info,(uint32_t)(esp_timer_get_time()/1000));
  taskEXIT_CRITICAL(&progress_lock);
  if(ok&&!strcmp(info.kind,"saved"))ESP_LOGW("sync","Playlist saved: %s (%u/%u)",info.playlist,info.playlists_ready,info.playlist_count);
  return ok;
}
static bool pull_cancelled(void){return atomic_load(&cancel)||!pearl_network_connected();}
static void pull_progress(const pearl_transfer_info *info){
 taskENTER_CRITICAL(&progress_lock);pearl_progress_update(&content_progress,info,(uint32_t)(esp_timer_get_time()/1000));taskEXIT_CRITICAL(&progress_lock);
 transferred=info->completed_bytes+info->file_bytes;
}
static const char *messages[] = {
 "Ready to sync\n\nChoose music, podcasts or books on the library computer. Pause playback before starting.",
 "Connecting to WiFi\nUsing your saved networks.",
 "Finding your library\nLooking for the library computer on WiFi.",
 "Waiting for your library\nThe computer is checking which files are needed.",
 "Updating your library\nAdding playlists, artwork and lyrics.",
 "Your music is ready!\nOpen Playlists to listen. WiFi is turning off.",
 "Sync stopped\nYour existing music is safe. Check the library computer, then try again.",
 "Pause your music first\nThen tap Start sync again.",
 "The card is full\nFree some space on the card, then try again.",
 "Could not connect\nOpen WiFi setup, check your network, then try again.",
 "Library not found\nKeep the sync service running on the same WiFi, then try again.",
 "Library is preparing\nThe computer is not ready yet. Try again shortly.",
 "Library is busy\nAnother sync is running. Try again shortly.",
 "Sync cancelled\nYour existing music is safe.",
 "Connection lost\nCheck WiFi, then try again. Your existing music is safe.",
 "Sync timed out\nCheck the library computer, then try again. Your existing music is safe.",
 "Card is busy\nWait for the card operation to finish, then try again.",
 "Plex prefix unavailable\nCheck the prefix in WiFi setup and on the library computer."
};
pearl_sync_view pearl_sync_snapshot(void) {
  pearl_sync_view view={.busy=atomic_load(&busy)};
  if(!view.busy){
    device_wifi_profiles_state profiles=pearl_network_profiles();
    if(profiles!=DEVICE_WIFI_PROFILES_SAVED&&!pearl_network_connected()){
      view.needs_wifi=profiles==DEVICE_WIFI_PROFILES_EMPTY;
      snprintf(view.title,sizeof(view.title),"%s",view.needs_wifi?"WiFi setup needed":"Checking saved WiFi");
      snprintf(view.context,sizeof(view.context),"%s",view.needs_wifi?
        "Connect this player to your home WiFi, then start sync.":
        "Wait a moment, or open WiFi setup from Library.");
      return view;
    }
  }
  pearl_transfer_progress progress;
  char error_copy[160];taskENTER_CRITICAL(&progress_lock);progress=content_progress;memcpy(error_copy,pull_error,sizeof(error_copy));taskEXIT_CRITICAL(&progress_lock);
  unsigned current=atomic_load(&stage);
  if(current==3) {
    pearl_progress_view(&progress,(uint32_t)(esp_timer_get_time()/1000),&view);
    if(!progress.known&&atomic_load(&transferred)) {
      snprintf(view.detail,sizeof(view.detail),"Receiving playlist updates");
      snprintf(view.timing,sizeof(view.timing),"%s",atomic_load(&quiet)>=15?"Waiting for the computer...":"Time estimate unavailable");
    }
  } else {
    const char *message=messages[current],*split=strchr(message,'\n');
    snprintf(view.title,sizeof(view.title),"%.*s",split?(int)(split-message):(int)strlen(message),message);
    snprintf(view.context,sizeof(view.context),"%s",split?split+1:"");
    if(current==0)snprintf(view.detail,sizeof(view.detail),"Bring music, podcasts and books along");
    if(current==4) {
      snprintf(view.title,sizeof(view.title),"%s",progress.info.playlist[0]?progress.info.playlist:"Your playlists");
      snprintf(view.detail,sizeof(view.detail),"Updating your library");
      snprintf(view.timing,sizeof(view.timing),"Almost ready to listen");
      view.determinate=true;view.percent=100;
    } else if(current==5) {
      view.complete=true;view.determinate=true;view.percent=100;
      snprintf(view.detail,sizeof(view.detail),"%s",progress.known&&!progress.info.songs_total?"No new songs needed":"Your playlists are up to date");
      if(progress.known&&!progress.info.playlist_count) {
        view.complete=false;view.determinate=false;
        snprintf(view.detail,sizeof(view.detail),"No PP: playlists found");
        snprintf(view.context,sizeof(view.context),"Create a PP: music playlist in Plex, then sync again.");
      }
    }
  }
  view.playlists_ready=progress.info.playlists_ready;
  if((current==6||current==13||current==14||current==15)&&progress.known&&atomic_load(&transferred))
    snprintf(view.context,sizeof(view.context),"Completed songs are kept. Start sync to continue.");
  if(universal_pull&&current==5&&progress.info.songs_total){snprintf(view.title,sizeof(view.title),"Your library is ready");snprintf(view.detail,sizeof(view.detail),"Music, podcasts and books are up to date");snprintf(view.context,sizeof(view.context),"Open your library to listen offline. WiFi is turning off.");}
  if(universal_pull&&current==5&&!progress.info.songs_total){view.complete=false;view.determinate=false;snprintf(view.title,sizeof(view.title),"Nothing queued");snprintf(view.detail,sizeof(view.detail),"Choose music, podcasts or books");snprintf(view.context,sizeof(view.context),"Prepare your selection on the library computer, then sync again.");}
  if(universal_pull&&current==6&&error_copy[0]){snprintf(view.title,sizeof(view.title),"Sync not finished");snprintf(view.detail,sizeof(view.detail),"%.95s",error_copy);snprintf(view.context,sizeof(view.context),"Existing library stays on the card. Retry to continue.");}
  view.busy=atomic_load(&busy);
  return view;
}
void pearl_sync_status(char *out, unsigned size) {
  pearl_sync_view view=pearl_sync_snapshot();
  snprintf(out,size,"%s\n%s\n%s\n%s\n%s",view.title,view.detail,view.context,view.count,view.timing);
}
void pearl_sync_cancel(void) { atomic_store(&cancel,true); }
bool pearl_sync_busy(void) { return atomic_load(&busy); }
bool pearl_sync_source(const char *url) {
  if(!strcmp(url,"auto"))url="";
  if ((url[0]&&strncmp(url, "http://", 7)) || strlen(url) > 160 || strchr(url, '\n') ||
      strchr(url, '@'))
    return false;

  nvs_handle_t h;

  if (nvs_open("pearl_sync", NVS_READWRITE, &h) != ESP_OK)
    return false;
  esp_err_t e = nvs_set_str(h, "source", url);

  if (e == ESP_OK)
    e = nvs_commit(h);
  nvs_close(h);
  return e == ESP_OK;
}
static bool prefix_valid(const char *prefix) {
  const char *letters="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
  size_t n=strlen(prefix);
  if(!n)return true;
  if(n<2||n>=PEARL_PLEX_PREFIX_SIZE||prefix[n-1]!=':'||!strchr(letters,prefix[0]))return false;
  return strspn(prefix,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 _-")==n-1;
}
bool pearl_sync_prefix_read(char prefix[PEARL_PLEX_PREFIX_SIZE]) {
  prefix[0]=0;
  nvs_handle_t h;
  esp_err_t result=nvs_open("pearl_sync",NVS_READONLY,&h);
  if(result==ESP_ERR_NVS_NOT_FOUND)return true;
  if(result!=ESP_OK)return false;
  size_t bytes=PEARL_PLEX_PREFIX_SIZE;
  result=nvs_get_str(h,"plex_prefix",prefix,&bytes);
  nvs_close(h);
  return result==ESP_ERR_NVS_NOT_FOUND||(result==ESP_OK&&prefix_valid(prefix));
}
bool pearl_sync_prefix_write(const char *prefix) {
  if(!prefix_valid(prefix)||pearl_sync_busy())return false;
  nvs_handle_t h;
  if(nvs_open("pearl_sync",NVS_READWRITE,&h)!=ESP_OK)return false;
  esp_err_t result=nvs_set_str(h,"plex_prefix",prefix);
  if(result==ESP_OK)result=nvs_commit(h);
  nvs_close(h);
  return result==ESP_OK;
}
bool pearl_sync_account(const char *settings) {
  if(pearl_sync_busy())return false;
  sync_account account={0};
  bool clear=!strcmp(settings,"clear");
  if(!clear){
    const char *separator=strchr(settings,' ');
    if(!separator)return false;
    size_t url_size=separator-settings;
    const char *key=separator+1;
    const char *url_chars="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.:_/[]";
    const char *key_chars="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~+/=";
    if(url_size<=8||url_size>=sizeof(account.url)||strncmp(settings,"https://",8)||settings[8]=='/'||
       strspn(settings,url_chars)!=url_size||!*key||strlen(key)>=sizeof(account.key)||
       strspn(key,key_chars)!=strlen(key))return false;
    if(settings[url_size-1]=='/')url_size--;
    memcpy(account.url,settings,url_size);
    strcpy(account.key,key);
  }
  nvs_handle_t handle;
  esp_err_t result=nvs_open("pearl_sync",NVS_READWRITE,&handle);
  if(result==ESP_OK){
    result=clear?nvs_erase_key(handle,"abs_account"):nvs_set_blob(handle,"abs_account",&account,sizeof(account));
    if(clear&&result==ESP_ERR_NVS_NOT_FOUND)result=ESP_OK;
    if(result==ESP_OK)result=nvs_commit(handle);
    nvs_close(handle);
  }
  mbedtls_platform_zeroize(&account,sizeof(account));
  return result==ESP_OK;
}
extern void pearl_ftp_close(void);

static __attribute__((noinline)) bool connected(void) {
  int64_t before=esp_timer_get_time();
  bool value = pearl_network_connected();
  atomic_fetch_add(&network_us,(unsigned)(esp_timer_get_time()-before));
  return value;
}
static bool library_alive(const char *base) {
  char health[208];
  size_t n=strlen(base);
  if(n&&base[n-1]=='/')n--;
  snprintf(health,sizeof(health),"%.*s/health",(int)n,base);
  esp_http_client_config_t config={.url=health,.timeout_ms=1500,
    .buffer_size=512,.disable_auto_redirect=true};
  esp_http_client_handle_t client=esp_http_client_init(&config);
  if(!client)return false;
  esp_err_t result=esp_http_client_perform(client);
  int status=esp_http_client_get_status_code(client);
  esp_http_client_cleanup(client);
  ESP_LOGI("sync","Library probe %s result=%s status=%d",base,esp_err_to_name(result),status);
  return result==ESP_OK&&status==200;
}
static void choose_library(char *url,unsigned size,const char *saved,bool dns) {
  if(dns) {
    mdns_result_t *results=NULL;
    if(mdns_query_ptr("_pearlpod-sync","_tcp",3000,8,&results)==ESP_OK&&results) {
      for(mdns_result_t *service=results;service&&!url[0]&&!atomic_load(&cancel);service=service->next)
        for(mdns_ip_addr_t *ip=service->addr;ip&&!url[0]&&!atomic_load(&cancel);ip=ip->next)
          if(ip->addr.type==ESP_IPADDR_TYPE_V4) {
            char candidate[200];
            snprintf(candidate,sizeof(candidate),"http://" IPSTR ":%u",IP2STR(&ip->addr.u_addr.ip4),service->port);
            if(library_alive(candidate))snprintf(url,size,"%s",candidate);
          }
      mdns_query_results_free(results);
    }
  }
  /* Saved addresses are a fallback, never a reason to skip LAN discovery. */
  if(!url[0]&&saved[0]&&!atomic_load(&cancel)&&library_alive(saved))snprintf(url,size,"%s",saved);
}
static void task(void *arg) {
  (void)arg;
  bool ftp = false, dns = false, success = false, card_full = false, audio_released=false, refresh_library=true, index_invalidated=false;
  int failure=6;
  sync_account account={0};
  char prefix[PEARL_PLEX_PREFIX_SIZE];
  int64_t session_start=esp_timer_get_time();
  stage = 1;
  unsigned audio_before=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
  if(!pearl_audio_release_for_sync())goto done;
  audio_released=true;
  if(pearl_removal_pending("/sdcard/music")){
    universal_pull=true;
    taskENTER_CRITICAL(&progress_lock);
    snprintf(pull_error,sizeof(pull_error),"Card removal paused. Rescan card to retry.");
    taskEXIT_CRITICAL(&progress_lock);
    goto done;
  }
  ESP_LOGW("sync","Playback released internal_before=%u internal_after=%u",audio_before,(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
  pearl_network_connect();

  int64_t start = esp_timer_get_time();

  while (!atomic_load(&cancel) && !connected() &&
         esp_timer_get_time() - start < 40000000) {
    elapsed=(esp_timer_get_time()-session_start)/1000000;
    vTaskDelay(pdMS_TO_TICKS(200));
  }
  if (atomic_load(&cancel) || !connected()) { failure=9; goto done; }

  connect_us=esp_timer_get_time()-session_start;
  int8_t power;
  if(esp_wifi_get_max_tx_power(&power)==ESP_OK)tx_before=power;
  tx_result=esp_wifi_set_max_tx_power(84); /* Highest accepted SDK request; PHY limits still apply. */
  if(esp_wifi_get_max_tx_power(&power)==ESP_OK)tx_after=power;
  ps_result=esp_wifi_set_ps(WIFI_PS_NONE); /* Radio is off at completion. */
  stage = 2;
  int64_t discovery_start=esp_timer_get_time();
  char url[200] = {0},saved[200]={0};
  nvs_handle_t h;

  if(probe_url[0])snprintf(url,sizeof(url),"%s",probe_url);
  else if (nvs_open("pearl_sync", NVS_READONLY, &h) == ESP_OK) {
    size_t n = sizeof(saved);
    nvs_get_str(h, "source", saved, &n);
    n=sizeof(account);
    esp_err_t account_result=nvs_get_blob(h,"abs_account",&account,&n);
    nvs_close(h);
    if(account_result!=ESP_ERR_NVS_NOT_FOUND&&(account_result!=ESP_OK||n!=sizeof(account)||
       !memchr(account.url,0,sizeof(account.url))||!memchr(account.key,0,sizeof(account.key))||
       strncmp(account.url,"https://",8)||!account.key[0])){
      universal_pull=true;
      taskENTER_CRITICAL(&progress_lock);
      snprintf(pull_error,sizeof(pull_error),"Reconfigure the Audiobookshelf account over USB.");
      taskEXIT_CRITICAL(&progress_lock);
      goto done;
    }
  }
  if (mdns_init() == ESP_OK) {
    dns = true;
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char name[32];
    snprintf(name, sizeof(name), "pearlpod-%02x%02x%02x", mac[3], mac[4],
             mac[5]);
    mdns_hostname_set(name);

    mdns_txt_item_t txt[] = {{"version", "1"}, {"ftp_port", "2121"}};
    mdns_service_add("PearlPod", "_pearlpod", "_tcp", 80, txt, 2);

  }
  if(account.key[0])snprintf(url,sizeof(url),"%s",account.url);
  else if(!probe_url[0])choose_library(url,sizeof(url),saved,dns);
  discovery_us=esp_timer_get_time()-discovery_start;
  if (!url[0]) { failure=10; goto done; }
  ESP_LOGW("sync","Selected library %s",url);

  if(!probe_url[0]&&!pearl_sync_prefix_read(prefix)){failure=17;goto done;}
  if(!probe_url[0]&&(!prefix[0]||account.key[0])) {
    stage=3;universal_pull=true;
    char error_detail[160];pearl_pull_result pull=pearl_media_pull(url,"/sdcard/music",account.key[0]?account.key:NULL,prefix,pull_cancelled,pull_progress,error_detail,sizeof(error_detail));
    taskENTER_CRITICAL(&progress_lock);memcpy(pull_error,error_detail,sizeof(pull_error));taskEXIT_CRITICAL(&progress_lock);
    if(pull==PEARL_PULL_OK){success=true;refresh_library=true;goto done;}
    if(pull!=PEARL_PULL_UNSUPPORTED){failure=6;goto done;}
    universal_pull=false; /* Only an unsupported endpoint permits legacy FTP. */
    taskENTER_CRITICAL(&progress_lock);pearl_progress_reset(&content_progress);taskEXIT_CRITICAL(&progress_lock);
  }
  mkdir("/sdcard/music/.pearl", 0755);
  mkdir("/sdcard/music/.pearl/objects", 0755);
  mkdir("/sdcard/music/.pearl/catalogs", 0755);

  /* Keep staged objects for retry. Collect only after successful activation. */
  unlink("/sdcard/music/.pearl/ready");
  unlink("/sdcard/music/.pearl/ready.tmp");
  unlink("/sdcard/music/.pearl/error.txt");

  if (!ftp_init())
    goto done;

  ftp = true;
  ftp_enable();
  ftp_run(0);
  ftp_run(0);

  size_t used = strlen(url);

  if (used && url[used - 1] == '/')
    url[--used] = 0;

  const char *route=!probe_url[0]&&prefix[0]?"/music-sync":"/sync";
  if (used + strlen(route) >= sizeof(url))goto done;
  strcat(url,route);

  esp_http_client_config_t cfg = {.url = url,
                                  .timeout_ms = 5000,
                                  .buffer_size = 1024,
                                  .buffer_size_tx = 512,
                                  .disable_auto_redirect = true};

  esp_http_client_handle_t client = esp_http_client_init(&cfg);

  if (!client)
    goto done;

  uint64_t total = 0, available = 0;
  if (esp_vfs_fat_info("/sdcard", &total, &available) != ESP_OK) {
    esp_http_client_cleanup(client);
    goto done;
  }
  char body[96];
  snprintf(body, sizeof(body), "{\"ftp_port\":2121,\"free_bytes\":%llu,\"progress_version\":1}",
           (unsigned long long)available);
  esp_http_client_set_method(client, HTTP_METHOD_POST);
  esp_http_client_set_header(client, "Content-Type", "application/json");
  if(!probe_url[0]&&prefix[0]&&esp_http_client_set_header(client,"X-PearlPod-Plex-Prefix",prefix)!=ESP_OK){
    esp_http_client_cleanup(client);goto done;
  }
  esp_http_client_set_post_field(client, body, strlen(body));

  int64_t trigger_start=esp_timer_get_time();
  esp_err_t result = esp_http_client_perform(client);
  trigger_us=esp_timer_get_time()-trigger_start;
  int status = esp_http_client_get_status_code(client);
  esp_http_client_cleanup(client);

  if (result != ESP_OK || status != 202) {
    failure=status==503?11:status==409?12:(!probe_url[0]&&prefix[0]&&(status==404||status==422))?17:6; goto done;
  }

  stage = 3;
  start = esp_timer_get_time();
  int64_t last = start, last_data=start;
  unsigned prior_bytes=0;
  int64_t last_yield=start, next_marker_check=start;
  int64_t limit=probe_url[0]?300000000LL:7200000000LL;

  while (!atomic_load(&cancel) && esp_timer_get_time() - start < limit &&
         connected()) {
    int64_t now = esp_timer_get_time();

    int run_result=ftp_run((now-last)/1000);
    unsigned run_duration=esp_timer_get_time()-now;
    atomic_fetch_add(&loop_calls,1);atomic_fetch_add(&loop_us,run_duration);
    if(run_duration>atomic_load(&loop_max_us))loop_max_us=run_duration;
    if(run_result<0)break;
    last = now;
    unsigned bytes=pearl_ftp_received_bytes();
    if(bytes&&!probe_url[0]&&!index_invalidated){
      if(!pearl_index_invalidate("/sdcard/music")){failure=6;ESP_LOGE("sync","Cannot invalidate library index");break;}
      index_invalidated=true;
    }
    taskENTER_CRITICAL(&progress_lock);
    pearl_progress_sample(&content_progress,pearl_ftp_file_received(),(uint32_t)(now/1000));
    taskEXIT_CRITICAL(&progress_lock);
    bool made_progress=bytes!=prior_bytes;
    if(made_progress) { last_data=now;prior_bytes=bytes; }
    transferred=bytes;quiet=(now-last_data)/1000000;
    if(now-last_data>=180000000LL) { failure=15;break; }
    elapsed=(now-session_start)/1000000;

    bool check_markers=!probe_url[0] && now>=next_marker_check && ftp_getstate()==E_FTP_STE_READY;
    if(check_markers)next_marker_check=now+1000000;
    int64_t marker_start=esp_timer_get_time();
    FILE *failed = check_markers
                       ? fopen("/sdcard/music/.pearl/error.txt", "rb") : NULL;
    if (failed) {
      char reason[32] = {0};
      card_full = fgets(reason, sizeof(reason), failed) && !strncmp(reason, "card_full", 9);
      fclose(failed);
      break;
    }
    FILE *ready = check_markers
                      ? fopen("/sdcard/music/.pearl/ready", "rb")
                      : NULL;

    atomic_fetch_add(&marker_us,(unsigned)(esp_timer_get_time()-marker_start));
    if (ready) {
      char sha[67] = {0};
      bool read = fgets(sha, sizeof(sha), ready) != NULL;
      fclose(ready);
      sha[strcspn(sha, "\r\n")] = 0;

      pearl_ftp_close();
      ftp = false;
      stage = 4;
      pearl_network_off(); /* Upload is complete; release radio RAM before parsing. */

      taskENTER_CRITICAL(&progress_lock);
      bool no_delta=content_progress.known && content_progress.info.total_bytes==0;
      taskEXIT_CRITICAL(&progress_lock);
      bool unchanged=read && no_delta && pearl_managed_is_active(sha);
      if (read && pearl_audio_state().paused && pearl_managed_activate(sha)) {
        success = true;
        refresh_library=!unchanged;
        if(refresh_library) pearl_managed_collect();
        else ESP_LOGW("sync","Unchanged catalog; keeping current library");
        /* Rescan after the audio worker has been restored. */
      }
      ESP_LOGW("sync","Activation complete success=%d stack_remaining=%u",success,(unsigned)uxTaskGetStackHighWaterMark(NULL));
      break;
    }
    /* Drain ready data without a sleep after every chunk. Yield on idle,
     * or every 20 ms while busy so UI/control tasks keep running. */
    if(!made_progress || esp_timer_get_time()-last_yield>=20000) {
      int64_t before=esp_timer_get_time();vTaskDelay(1);
      atomic_fetch_add(&yield_us,(unsigned)(esp_timer_get_time()-before));
      last_yield=esp_timer_get_time();
    }
  }
  if (!success && !card_full && !connected()) failure=14;
  else if (!success && esp_timer_get_time()-start>=limit) failure=15;
done:
  mbedtls_platform_zeroize(&account,sizeof(account));
  if (ftp)
    pearl_ftp_close();

  if (dns)
    mdns_free();

  pearl_network_shutdown();
  if(audio_released){
    bool restored=pearl_audio_restore_from_sync();
    ESP_LOGW("sync","Playback restored=%d internal_free=%u",restored,(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    if(!restored){success=false;failure=6;}
    else if(refresh_library&&(success||(!probe_url[0]&&atomic_load(&transferred))))pearl_library_rescan_after_sync();
    else if(success&&index_invalidated)pearl_library_index_refresh();
  }
  stage = success ? 5 : cancel ? 13 : card_full ? 8 : failure;
  pearl_trace_probe(false);probe_url[0]=0;
  busy = false;
  vTaskDelete(NULL);
}
static bool start_sync(const char *override) {
  if (atomic_load(&busy)||pearl_trace_sd_busy()) return false;
  if (pearl_network_profiles()!=DEVICE_WIFI_PROFILES_SAVED&&!pearl_network_connected()) return false;
  if (!pearl_audio_state().paused) {stage=7;return false;}
  if (atomic_exchange(&busy,true))return false;
  if(pearl_library_changing()){busy=false;stage=16;return false;}
  snprintf(probe_url,sizeof(probe_url),"%s",override?override:"");
  pearl_trace_probe(override!=NULL);
  cancel=false;universal_pull=false;taskENTER_CRITICAL(&progress_lock);pull_error[0]=0;taskEXIT_CRITICAL(&progress_lock);
  elapsed=quiet=transferred=0;
  taskENTER_CRITICAL(&progress_lock);pearl_progress_reset(&content_progress);taskEXIT_CRITICAL(&progress_lock);
  pearl_ftp_set_progress_handler(content_update);
  tx_before=tx_after=-1;tx_result=ps_result=0;
  loop_us=loop_max_us=loop_calls=yield_us=connect_us=discovery_us=trigger_us=marker_us=network_us=0;
  pearl_ftp_reset_progress();stage=1;
  if (xTaskCreate(task,"sync",12288,NULL,2,NULL)!=pdPASS){
    pearl_trace_probe(false);probe_url[0]=0;busy=false;stage=6;return false;
  }
  return true;
}
void pearl_sync_start(void){start_sync(NULL);}

bool pearl_sync_shutdown(void) {
  cancel = true;
  for (unsigned i = 0; i < 250 && busy; i++)
    vTaskDelay(pdMS_TO_TICKS(20));
  return !busy;
}

bool pearl_sync_probe_start(const char *url){
 if(strncmp(url,"http://",7)||strlen(url)>160||strchr(url,'\n')||strchr(url,'\r')||strchr(url,'@'))return false;
 return start_sync(url);
}
