// Runtime data is supplied by the owner. It is not part of the application.
#include "identity.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include "mbedtls/sha256.h"
#include <stdatomic.h>
static _Atomic(uint8_t *) cached;
static const esp_partition_t *slot(void){
 return esp_partition_find_first(ESP_PARTITION_TYPE_DATA,0x40,"hpdata");
}
static bool valid(const uint8_t *data,size_t n){
 static const uint8_t expected[]={0x9a,0x6d,0x03,0xc8,0x58,0xd9,0xcf,0x64,0xba,0x86,0xfd,0xbe,0x6c,0xf0,0xbe,0xec,0x12,0x97,0xd2,0xe4,0x5e,0x60,0x61,0x62,0xb1,0x9f,0x38,0x57,0xef,0xae,0x4f,0xf4};
 uint8_t out[32];
 return n==HP_BYTES && !mbedtls_sha256(data,n,out,0) && !memcmp(out,expected,32);
}
static bool load(void){
 const esp_partition_t *p=slot();
 if(!p||p->size<HP_BYTES)return false;
 uint8_t *b=heap_caps_malloc(HP_BYTES,MALLOC_CAP_SPIRAM);
 if(!b)return false;
 if(esp_partition_read(p,0,b,HP_BYTES)!=ESP_OK||!valid(b,HP_BYTES)){free(b);return false;}
 cached=b;return true;
}
void hp_init(void){load();}
bool hp_store(const uint8_t *b,size_t n){
 const esp_partition_t *p=slot();
 return !cached && p && valid(b,n) && esp_partition_erase_range(p,0,p->size)==ESP_OK &&
        esp_partition_write(p,0,b,n)==ESP_OK && load();
}
bool hp_installed(void){return cached!=NULL;}
const uint8_t *hp_data(void){return cached;}
