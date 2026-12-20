#pragma once
#include "esp_ota_ops.h"
#include "esp_app_format.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include <stdatomic.h>
extern const uint8_t pub[] asm("_binary_release_pem_start");

extern bool maintenance_begin(void);
extern void maintenance_end(void);

static bool exact(httpd_req_t *r,uint8_t *p,size_t n,int64_t deadline){
 while(n){
  if(esp_timer_get_time()>deadline)return false;
  int k=httpd_req_recv(r,(char*)p,n);
  if(k<=0)return false;
  p+=k;n-=k;
 }
 return true;
}
static bool authorized(const uint8_t *header,size_t n){
 uint32_t len=0;memcpy(&len,header+8,4);
 if(memcmp(header,"PB23OTA1",8)||len!=n||header[44]<8||header[44]>72)return false;
 mbedtls_pk_context pk;mbedtls_pk_init(&pk);
 bool ok=!mbedtls_pk_parse_public_key(&pk,pub,strlen((const char*)pub)+1) &&
         !mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,header+12,32,header+45,header[44]);
 mbedtls_pk_free(&pk);
 return ok;
}
static bool image_target(const uint8_t *data){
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
 return a==2 && (b>y || (b==y && c>=z));
}
static esp_err_t update(httpd_req_t *r){
 if(!from_ap(r))return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"hotspot only");
 const esp_partition_t *slot=esp_ota_get_next_update_partition(NULL);
 if(!slot||r->content_len<128+1024||r->content_len>128+slot->size)
  return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"invalid OTA layout or size");
 if(!maintenance_begin())return resp(r,"打印或启动任务尚未完成，请稍后再试");
 bool success=false;esp_ota_handle_t handle=0;
 uint8_t header[128],hash[32],*buf=heap_caps_malloc(4096,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 size_t left=r->content_len-128;
 mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
 const char *msg="签名或目标机型不符，保留当前版本";
 int64_t deadline=esp_timer_get_time()+180000000;
 if(!buf||!exact(r,header,sizeof header,deadline)||!authorized(header,left)||
    !exact(r,buf,1024,deadline)||!image_target(buf))goto done;
 msg="升级中断或校验失败，保留当前版本";
 if(mbedtls_sha256_starts(&ctx,0)||esp_ota_begin(slot,OTA_WITH_SEQUENTIAL_WRITES,&handle)!=ESP_OK)goto done;
 for(size_t n=1024;;){
  if(mbedtls_sha256_update(&ctx,buf,n)||esp_ota_write(handle,buf,n)!=ESP_OK)goto done;
  left-=n;if(!left)break;
  n=left>4096?4096:left;
  if(!exact(r,buf,n,deadline))goto done;
 }
 if(mbedtls_sha256_finish(&ctx,hash)||memcmp(hash,header+12,32))goto done;
 esp_err_t e=esp_ota_end(handle);handle=0;
 if(e!=ESP_OK||esp_ota_set_boot_partition(slot)!=ESP_OK)goto done;
 success=true;msg="已校验，正在重启。请重新连接，刷新后核对版本和分区。";
done:
 if(handle)esp_ota_abort(handle);
 free(buf);mbedtls_sha256_free(&ctx);
 if(!success)maintenance_end();

 httpd_resp_set_hdr(r,"Connection","close");
 esp_err_t result=resp(r,msg);
 if(success){vTaskDelay(pdMS_TO_TICKS(900));esp_restart();}
 return result;
}
static void confirm_start(bool live){
 const esp_partition_t *current=esp_ota_get_running_partition();
 esp_ota_img_states_t st;
 if(current&&esp_ota_get_state_partition(current,&st)==ESP_OK&&st==ESP_OTA_IMG_PENDING_VERIFY){
  esp_netif_ip_info_t ip={0};
  bool good=live&&status()!=4&&heap_caps_get_total_size(MALLOC_CAP_SPIRAM)>=7*1024*1024&&
            esp_netif_get_ip_info(ap,&ip)==ESP_OK&&ip.ip.addr!=0;
  if(good&&esp_ota_mark_app_valid_cancel_rollback()==ESP_OK)return;
  esp_ota_mark_app_invalid_rollback_and_reboot();
  esp_restart();
 }
}
