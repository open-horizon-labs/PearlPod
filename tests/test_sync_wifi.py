"""Check the production sync starter before it can schedule Wi-Fi or stop audio."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / 'main/sync.c').read_text()
starter = source[source.index('static bool start_sync('):source.index('void pearl_sync_start(')]
platform = r'''
#include <assert.h>
#include <stdio.h>
#include <stdatomic.h>
#include "sync_progress.h"
enum {DEVICE_WIFI_PROFILES_UNKNOWN, DEVICE_WIFI_PROFILES_EMPTY, DEVICE_WIFI_PROFILES_SAVED};
static atomic_bool busy, cancel, universal_pull;
static atomic_int stage;
static int profiles;
static bool connected, paused=true, library_changing;
static unsigned workers, resets;
static char probe_url[161],pull_error[160];
static unsigned elapsed,quiet,transferred, progress_lock;
static unsigned tx_before,tx_after,tx_result,ps_result,loop_us,loop_max_us,loop_calls,yield_us;
static unsigned connect_us,discovery_us,trigger_us,marker_us,network_us;
static pearl_transfer_progress content_progress;
static bool pearl_trace_sd_busy(void){return false;}
static bool pearl_network_connected(void){return connected;}
static int pearl_network_profiles(void){return profiles;}
static bool pearl_library_changing(void){return library_changing;}
static struct { bool paused; } audio_state={true};
static void pearl_trace_probe(bool p){(void)p;}
#define pearl_audio_state() (audio_state.paused=paused, audio_state)
#define taskENTER_CRITICAL(lock) (void)(lock)
#define taskEXIT_CRITICAL(lock) (void)(lock)
#define pdPASS 1
static void task(void *arg){(void)arg;assert(!"worker should be scheduled, not run");}
static int xTaskCreate(void(*fn)(void*),const char *name,unsigned stack,void *arg,int priority,void *out){
    (void)name;(void)stack;(void)arg;(void)priority;(void)out;assert(fn==task);workers++;return pdPASS;
}
static void content_update(void){}
static void pearl_ftp_set_progress_handler(void(*cb)(void)){assert(cb==content_update);}
void pearl_progress_reset(pearl_transfer_progress *p){assert(p==&content_progress);resets++;}
static void pearl_ftp_reset_progress(void){}
'''
cases = r'''
int main(void) {
    assert(!start_sync(NULL)); /* Profile lookup is in progress. */
    profiles=DEVICE_WIFI_PROFILES_EMPTY;
    assert(!start_sync(NULL)&&!busy&&!stage&&!resets&&!workers);
    assert(!start_sync("http://192.0.2.2")&&!workers);
    profiles=DEVICE_WIFI_PROFILES_SAVED;paused=false;
    assert(!start_sync(NULL)&&stage==7&&!workers);
    paused=true;
    library_changing=true;assert(!start_sync(NULL)&&stage==16&&!busy&&!workers);
    library_changing=false;assert(start_sync(NULL)&&stage==1&&busy&&workers==1&&resets==1);
    assert(!start_sync(NULL)&&workers==1);
    busy=false;profiles=DEVICE_WIFI_PROFILES_EMPTY;connected=true;
    assert(start_sync(NULL)&&workers==2);
}
'''
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    (path / 'check.c').write_text(platform + starter + cases)
    subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-I', str(root / 'main'),
                    str(path / 'check.c'), '-o', str(path / 'check')], check=True)
    subprocess.run([str(path / 'check')], check=True)
print('Production sync requires a saved WiFi network or active connection before starting the worker.')
