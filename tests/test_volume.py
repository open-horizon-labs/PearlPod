"""Run actual DAC initialization and PCM emission silently, including full-scale peaks."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
audio = (root / 'main/audio.c').read_text()
init = audio[audio.index('static esp_err_t cs_write('):audio.index('static bool save(')]
emit = audio[audio.index('static bool write_output('):audio.index('static bool drain_stretch(')]
seams = r'''
#include "audio_volume.h"
#include "playback_speed.h"
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_NOT_FOUND -2
#define ESP_ERR_TIMEOUT -3
#define GPIO_MODE_OUTPUT 1
#define CONFIG_PEARL_BUTTON_DOWN 48
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
#define pdMS_TO_TICKS(x) (x)
typedef int esp_err_t;
#define I2C_NUM_0 0
#define I2C_ADDR_BIT_LEN_7 0
typedef void *i2c_master_bus_handle_t;
typedef void *i2c_master_dev_handle_t;
typedef struct { int dev_addr_length;unsigned device_address,scl_speed_hz; } i2c_device_config_t;
static i2c_master_dev_handle_t cs_device;
static int tx;
static unsigned attached,detached,address;
static unsigned writes;
static uint32_t addresses[64];static uint8_t values[64];
static void gpio_set_direction(int a,int b){(void)a;(void)b;}
static void gpio_set_level(int a,int b){(void)a;(void)b;}
static void vTaskDelay(int a){(void)a;}
static int i2c_master_get_bus_handle(int port,i2c_master_bus_handle_t *bus){
 assert(port==0);*bus=&tx;return ESP_OK;
}
static int i2c_master_bus_add_device(i2c_master_bus_handle_t bus,const i2c_device_config_t *c,i2c_master_dev_handle_t *dev){
 assert(bus==&tx&&!address&&c->scl_speed_hz==200000&&c->dev_addr_length==I2C_ADDR_BIT_LEN_7);
 address=c->device_address;*dev=&address;attached++;return ESP_OK;
}
static int i2c_master_bus_rm_device(i2c_master_dev_handle_t dev){
 assert(dev==&address&&address);address=0;detached++;return ESP_OK;
}
static uint32_t reg_address(const uint8_t *b){
 assert(b[3]==0);return (uint32_t)b[0]<<16|(uint32_t)b[1]<<8|b[2];
}
static int i2c_master_transmit_receive(i2c_master_dev_handle_t dev,const uint8_t *b,size_t bn,uint8_t *v,size_t vn,int ms){
 assert(dev==&address&&bn==4&&vn==1&&ms==60);
 if(address==0x30)return ESP_FAIL;
 uint32_t r=reg_address(b);
 *v=r==0x10000?0x43:r==0x10001?0x13:0x10;
 if(address==0x31&&r==0x10000)*v=0x42;
 return ESP_OK;
}
static int i2c_master_transmit(i2c_master_dev_handle_t dev,const uint8_t *b,size_t n,int ms){
 assert(dev==&address&&address==0x32&&n==5&&ms==60);
 addresses[writes]=reg_address(b);values[writes++]=b[4];return ESP_OK;
}
typedef struct {int volume;unsigned milliseconds,seconds;} pearl_state;
static pearl_state state;
static pearl_state pearl_audio_state(void){return state;}
static void publish(pearl_state s){state=s;}
static void error(const char *text){(void)text;assert(0);}
static bool service(int current){(void)current;return true;}
static int32_t output[4096],captured[8192];static size_t count;
static uint32_t phase;static int16_t previous[2];static bool have_previous;
static uint64_t frames_written;static uint32_t timeline_start,timeline_end;
static unsigned source_speed=100;
static int i2s_channel_write(int handle,const void *data,size_t bytes,size_t *done,int timeout){
 (void)handle;(void)timeout;assert(count+bytes/4<=8192);
 memcpy(captured+count,data,bytes);count+=bytes/4;*done=bytes;return ESP_OK;
}
static unsigned reg(uint32_t address){for(unsigned i=0;i<writes;i++)if(addresses[i]==address)return values[i];assert(0);return 0;}
'''
checks = r'''
int main(void){
 assert(dac_init()==ESP_OK);assert(attached==3&&detached==2&&address==0x32);assert(reg(0x90001)==0&&reg(0x90002)==0);
 assert(reg(0x20000)&0x10); /* Set output range while HP remains powered down. */
#if CONFIG_PEARL_HIGH_IMPEDANCE_OUTPUT
 assert(reg(0x80000)==0x31&&reg(0xb0000)==0x1e);
#else
 assert(reg(0x80000)==0x20&&reg(0xb0000)==0x1c);
#endif
 unsigned range=0,power=0;
 for(unsigned i=0;i<writes;i++){if(addresses[i]==0x80000)range=i;if(addresses[i]==0x20000&&!(values[i]&0x10))power=i;}
 assert(range&&power>range);
 assert(pearl_volume_gain(-1)==0&&pearl_volume_gain(0)==0);
 assert(pearl_volume_gain(100)==1&&pearl_volume_gain(101)==1);
 assert(pearl_volume_slot(40000.f,1)==32767*65536);
 assert(pearl_volume_slot(-40000.f,1)==INT32_MIN);
 float prior=0;
 const unsigned rates[]={44100,48000,96000,192000};
 const int16_t samples[]={32767,-32768,-32768,32767,32767,-32768,-32768,32767};
 for(int volume=0;volume<=PEARL_VOLUME_MAX;volume++){
  float gain=pearl_volume_gain(volume);assert(gain>=prior&&gain<=1);prior=gain;
  for(unsigned r=0;r<4;r++){
   state.volume=volume;count=0;phase=0;have_previous=false;frames_written=0;
   assert(emit(samples,4,2,rates[r],0));assert(count>=2);
   assert(captured[0]>=0&&captured[1]<=0);
   if(!volume)for(size_t i=0;i<count;i++)assert(captured[i]==0);
   if(volume==100){assert(captured[0]==32767*65536);assert(captured[1]==INT32_MIN);}
  }
 }
 /* A full second split across uneven source blocks must yield exactly 48000 frames. */
 const unsigned speech_rates[]={8000,24000,44100,48000,96000,192000};
 const int16_t mono[97]={0};
 for(unsigned r=0;r<sizeof(speech_rates)/sizeof(*speech_rates);r++){
  unsigned rate=speech_rates[r];
  phase=0;have_previous=false;frames_written=0;
  for(unsigned remaining=rate;remaining;){
   unsigned block=remaining>97?97:remaining;
   count=0;assert(emit(mono,block,1,rate,0));remaining-=block;
  }
  assert(frames_written==48000&&phase==0);
 }
 count=0;frames_written=0;timeline_start=75000;timeline_end=75100;source_speed=150;
 assert(write_output(4096,0)&&state.milliseconds==75064);
 assert(write_output(4096,0)&&state.milliseconds==75100);
 puts("Actual DAC modes, unity full scale, mute, monotonic gain and peak PCM emission: PASS");
}
'''
with tempfile.TemporaryDirectory(prefix='pearl-volume-') as directory:
    source = Path(directory) / 'volume.c'
    source.write_text(seams + init + emit + checks)
    for high_impedance in (0, 1):
        binary = Path(directory) / f'volume-{high_impedance}'
        subprocess.run(['cc', '-std=c17', '-Wall', '-Wextra', '-Werror',
                        '-fsanitize=address,undefined', f'-DCONFIG_PEARL_HIGH_IMPEDANCE_OUTPUT={high_impedance}',
                        '-I', str(root / 'main'), str(source), '-lm', '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
