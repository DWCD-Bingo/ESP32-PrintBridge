#pragma once
#include <string.h>
#include <stdio.h>
#include "sdkconfig.h"
#include "esp_app_format.h"
#include "esp_app_desc.h"
#include "esp_ota_ops.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
extern const uint8_t pub[] asm("_binary_release_pem_start");

// Verify the PB23OTA1 envelope: 128-byte header + raw application image.
static bool authorized(const uint8_t *header,size_t n){
 uint32_t len=0;memcpy(&len,header+8,4);
 if(memcmp(header,"PB23OTA1",8)||len!=n||header[44]<8||header[44]>72)return false;
 mbedtls_pk_context pk;mbedtls_pk_init(&pk);
 bool ok=!mbedtls_pk_parse_public_key(&pk,pub,strlen((const char*)pub)+1) &&
         !mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,header+12,32,header+45,header[44]);
 mbedtls_pk_free(&pk);
 return ok;
}

// Check chip/project/version of the first 1024 bytes of an application image.
// allow_same keeps manual LAN/hotspot uploads able to reinstall the same version;
// online upgrades require a strictly newer signed version.
static bool image_target_ex(const uint8_t *data,bool allow_same,char *out,size_t cap){
 esp_image_header_t hdr;memcpy(&hdr,data,sizeof hdr);
 esp_app_desc_t desc;
 memcpy(&desc,data+sizeof(hdr)+sizeof(esp_image_segment_header_t),sizeof desc);
 unsigned a,b,c;char extra;
 if(hdr.magic!=ESP_IMAGE_HEADER_MAGIC||hdr.chip_id!=CONFIG_IDF_FIRMWARE_CHIP_ID||
    desc.magic_word!=ESP_APP_DESC_MAGIC_WORD||
    strncmp(desc.project_name,esp_app_get_description()->project_name,sizeof desc.project_name))return false;
 desc.version[sizeof desc.version-1]=0;
 if(sscanf(desc.version,"%u.%u.%u%c",&a,&b,&c,&extra)!=3)return false;
 unsigned x,y,z;
 if(sscanf(esp_app_get_description()->version,"%u.%u.%u",&x,&y,&z)!=3)return false;
 bool newer=a>x || (a==x && (b>y || (b==y && (c>z || (allow_same && c==z)))));
 if(out&&cap){strncpy(out,desc.version,cap-1);out[cap-1]=0;}
 return a==x && newer;
}
static inline bool image_target(const uint8_t *data){return image_target_ex(data,true,NULL,0);}
