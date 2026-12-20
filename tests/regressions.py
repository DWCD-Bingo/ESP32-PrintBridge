"""Exercise the real installer and the embedded decision paths without a board."""
import contextlib, hashlib, io, pathlib, runpy, shutil, subprocess, sys, tempfile
from unittest.mock import patch

root=pathlib.Path(__file__).resolve().parents[1]
def installer(d,answers,expected,raw=None):
    images=d/'images'
    images.mkdir(exist_ok=True)
    (d/'tools').mkdir(exist_ok=True)
    entry=shutil.copy(root/'tools/install.py',d/'tools')
    sums=[]
    for image in ['bootloader.bin','partition-table.bin','app.bin','ota_data_initial.bin']:
        (images/image).write_bytes(image.encode())
        sums.append(hashlib.sha256(image.encode()).hexdigest()+'  images/'+image)
    (d/'SHA256SUMS').write_text('\n'.join(sums))
    log=[]
    def command(args,**kw):
        op=args[args.index('--baud')+2]
        log.append(op)
        if op=='flash_id':return 'ESP32-S3 Detected flash size: 16MB'
        if op=='write_flash' and '0x410000' in args:
            assert pathlib.Path(args[-1]).stat().st_size==128999
    def download(*args,**kw):
        log.append('download')
        if raw is None:raise OSError('offline')
        return io.BytesIO(raw)
    with patch.object(sys,'argv',[entry,'--port','fake','--mode','new','--driver','hp1020']), \
         patch('builtins.input',side_effect=answers),patch('urllib.request.urlopen',download), \
         patch('subprocess.run',command),patch('subprocess.check_output',command),contextlib.redirect_stdout(io.StringIO()):
        try:runpy.run_path(entry,run_name='__main__')
        except SystemExit:
            assert 'write_flash' not in expected
    assert log==expected,(log,expected)

def part(name,a,b):
    s=(root/'main'/name).read_text()
    start=s.index(a)
    return s[start:s.index(b,start)]
def host(d):
    code=r"""
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdatomic.h>
#include "main/drivers/registry.h"
enum{FAIL,WRONG,NEED_DATA,READY};
int64_t esp_timer_get_time(void){static int64_t t;t+=50000000;return t;}
bool removed;int cl,writes,live,fail_alloc,fail_write;
int identify(void){return 1;}
void usb_host_client_handle_events(int c,int t){}
void stage(const char *s){}
const char *fw_stage(int i){return "";}
bool sendbytes(const uint8_t *p,int k){writes++;return true;}
#define xSemaphoreTake(a,b) ((void)0)
#define xSemaphoreGive(a) ((void)0)
#define MALLOC_CAP_SPIRAM 0
typedef struct {size_t size;} esp_partition_t;
static esp_partition_t memory={131072};
static const esp_partition_t *slot(void){return &memory;}
static _Atomic(driver_id_t) cached_id;
static uint8_t *cached;
static bool valid(driver_id_t id,const uint8_t *b,size_t n){return driver_lookup(id)->fw_bytes==n;}
static bool write_slot(const esp_partition_t *p,const uint8_t *b,size_t n){
 if(fail_write){fail_write--;return false;}return true;
}
void *heap_caps_malloc(size_t n,int flags){
 if(fail_alloc)return NULL;
 live++;return malloc(n);
}
void release(void *p){if(p)live--;free(p);}
#define free release
""" +part('drivers/hp1020/storage.c','uint8_t *hp_copy','static bool write_slot')+part('drivers/hp1020/storage.c','bool hp_store','const char *hp_installed_key')+part('printer.c','static int prepare','static int init_device')+r"""
static char persisted[12];
static bool auto_save(const char *key){snprintf(persisted,12,"%s",key);return true;}
""" +part('network.h','static char auto_key','static bool auto_save')+part('network.h','static bool auto_set','static void auto_init')+part('network.h','bool driver_commit','static void auto_loop')+r"""
int main(void){
 static uint8_t a[128999]={1},b[129287]={2};
 assert(prepare(1,DRIVER_HP1020)==READY&&!writes);
 assert(prepare(0,DRIVER_HP1020)==NEED_DATA);
 assert(prepare(0,DRIVER_HP1022)==READY&&!writes);
 assert(prepare(-1,DRIVER_HP1020)==FAIL);
 auto_worker=true;
 assert(auto_set("hp1020")&&auto_state==1&&!strcmp(persisted,"hp1020"));
 unsigned stale=auto_generation;
 auto_fails=2;
 assert(auto_set("")&&auto_state==0&&!*persisted&&!auto_fails);
 assert(auto_set("hp1018"));auto_state=2;
 assert(!driver_commit(stale,DRIVER_HP1020,a,sizeof a));
 assert(driver_commit(auto_generation,DRIVER_HP1018,b,sizeof b));
 assert(hp_store(DRIVER_HP1020,a,sizeof a));
 assert(prepare(1,DRIVER_HP1020)==READY&&!writes);
 assert(prepare(0,DRIVER_HP1020)==READY&&writes==1);
 fail_alloc=1;assert(!hp_store(DRIVER_HP1018,b,sizeof b));fail_alloc=0;
 assert(hp_installed(DRIVER_HP1020));
 fail_write=1;assert(!hp_store(DRIVER_HP1018,b,sizeof b)&&hp_installed(DRIVER_HP1020));
 for(int i=0;i<100;i++){
  uint8_t *p=hp_copy(DRIVER_HP1020,sizeof a);
  assert(p&&hp_store(DRIVER_HP1018,b,sizeof b)&&*p==1);
  assert(!hp_copy(DRIVER_HP1020,sizeof a));
  free(p);
  assert(hp_store(DRIVER_HP1020,a,sizeof a)&&live==1);
 }
 free(cached);assert(!live);
 return 0;
}
"""
    subprocess.run(['cc','-std=c11','-I',str(root),'-x','c','-','-o',str(d/'logic')],text=True,input=code,check=True)
    subprocess.run([str(d/'logic')],check=True)
with tempfile.TemporaryDirectory() as temp:
    d=pathlib.Path(temp)
    base=['flash_id','download']
    flash=['erase_flash','write_flash']
    installer(d,['ERASE','AGREE',''],base)
    installer(d,['ERASE','AGREE',''],base,b'not gzip')
    installer(d,['ERASE','AGREE','SKIP'],base+flash)
    installer(d,['ERASE',''],['flash_id']+flash)
    installer(d,[''],['flash_id'])
    if len(sys.argv)>1:installer(d,['ERASE','AGREE'],base+flash,pathlib.Path(sys.argv[1]).read_bytes())
    host(d)
    print('Offline install, opt-out, stale commits, warm/cold start and 200 model changes OK')
