"""Exercise the actual boot wake gate, including release during display init."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'main/main.c').read_text();code=s[s.index('#define PEARL_WAKE_HINT_MS'):s.index('void app_main(void)')]
stubs=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include <setjmp.h>
#include <stdio.h>
#define PEARL_BUTTON_HOLD_MS 1800
#define CONFIG_PEARL_BUTTON_UP 0
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define pdMS_TO_TICKS(n) (n)
typedef void *esp_timer_handle_t;
static int player_panel;
static bool released,display_off,panel_sleep,wake_armed,hidden;
static int64_t now,release_at=-1,repress_at=-1;
static bool draw_held, saw_instruction;
static void wake_button_sample(void *arg);
static unsigned draws,percent,stopped,deleted;
static jmp_buf sleeping;
static int64_t esp_timer_get_time(void){return now;}
static int gpio_get_level(int p){(void)p;return released;}
static void *lv_scr_act(void){return 0;}
static unsigned lv_color_hex(unsigned n){return n;}
static void lv_obj_set_style_bg_color(void *p,unsigned c,int part){(void)p;(void)c;(void)part;}
static void pearl_power_hint_wake(bool held,unsigned p){
 assert(p<=100);if(!held){assert(!p);saw_instruction=true;}draw_held=held;percent=p;draws++;
}
static void lv_timer_handler(void){}
static void lv_refr_now(void *p){(void)p;}
static void vTaskDelay(unsigned ms){
 now+=ms*1000;
 if(release_at>=0&&now>=release_at){released=true;release_at=-1;}
 if(repress_at>=0&&now>=repress_at){released=false;repress_at=-1;}
 wake_button_sample(0);
}
static int esp_timer_stop(void *m){assert(m);stopped++;return 0;}
static int esp_timer_delete(void *m){assert(m);deleted++;return 0;}
static void pearl_power_hint_hide(void){hidden=true;}
static void esp_lcd_panel_disp_on_off(int p,bool on){(void)p;display_off=!on;}
static void panel_qspi_amoled_sleep(int p,bool sleep){(void)p;panel_sleep=sleep;}
static int esp_sleep_enable_ext0_wakeup(int pin,int level){assert(pin==0&&level==0);wake_armed=true;return 0;}
static void rtc_gpio_pullup_en(int pin){(void)pin;}
static void rtc_gpio_pulldown_dis(int pin){(void)pin;}
static void esp_deep_sleep_start(void){longjmp(sleeping,1);}
'''
tests=r'''
static void reset(void){
 now=0;release_at=repress_at=-1;released=false;atomic_store(&wake_press,0);
 atomic_store(&wake_confirmed,false);display_off=panel_sleep=wake_armed=hidden=false;
 draw_held=saw_instruction=false;draws=percent=stopped=deleted=0;
}
static void cancelled(void){
 if(!setjmp(sleeping)){wake_hold_finish((void*)1);assert(!"tap booted");}
 assert(display_off&&panel_sleep&&wake_armed&&hidden&&stopped==1&&deleted==1);
}
int main(void){
 reset();released=true;now=600000;wake_button_sample(0);cancelled();
 assert(saw_instruction&&draws>0&&!draw_held&&now==4100000);
 reset();wake_button_sample(0);now=400000;released=true;wake_button_sample(0);
 release_at=1500000;repress_at=1200000;now=800000;cancelled();
 assert(saw_instruction&&!draw_held&&percent==0&&now>=4900000);
 reset();wake_button_sample(0);now=700000;wake_hold_finish((void*)1);
 assert(percent==100&&draws>1&&hidden&&!display_off&&stopped==1&&deleted==1&&now==1800000);
 reset();released=true;now=700000;repress_at=1900000;wake_hold_finish((void*)1);
 assert(saw_instruction&&percent==100&&!display_off&&now==3700000);
 reset();wake_button_sample(0);now=2000000;released=true;wake_button_sample(0);
 wake_hold_finish((void*)1);assert(percent==100&&!display_off);
 puts("Wake gate: taps show instructions, fresh holds start, and expiry returns to sleep");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);src=p/'test.c';binary=p/'test';src.write_text(stubs+code+tests)
 subprocess.run(['cc','-std=c17','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(src),'-o',str(binary)],check=True)
 subprocess.run([str(binary)],check=True)
# The gate must run before touch/GUI workers, card scan, audio or network startup.
app=s[s.index('void app_main(void)'):]
gate=app.index('if(button_wake)wake_hold_finish(wake_monitor);')
assert gate<app.index('xTaskCreate(example_lvgl_port_task')
assert gate<app.index('gpio_deep_sleep_hold_dis()')

# A held button must route through the hint even after a power-on reset.
assert '!gpio_get_level(CONFIG_PEARL_BUTTON_UP);' in app[:app.index('esp_timer_handle_t wake_monitor')]
# Paint before the touch controller's two 200ms reset delays.
assert gate<app.index('esp_lcd_touch_new_i2c(')

assert gate<app.index("nvs_flash_init()")
