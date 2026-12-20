#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "cJSON.h"
#include "lwip/sockets.h"
#include "esp_timer.h"
#include "diagnostics.h"
extern bool web_submit(uint8_t*,size_t);
extern int status(void),jobs(void);
extern void start_printer(void);
#define ASSET(x) extern const uint8_t x[] asm("_binary_"#x"_gz_start"), x##_end[] asm("_binary_"#x"_gz_end")
ASSET(web); ASSET(pdf); ASSET(worker);
static esp_netif_t *sta,*ap;
#include "network.h"
#include "ap_address.h"
static bool from_ap(httpd_req_t *r){
 struct sockaddr_storage local={0};
 socklen_t l=sizeof local;
 esp_netif_ip_info_t info={0};
 if(esp_netif_get_ip_info(ap,&info)!=ESP_OK)return false;
 if(getsockname(httpd_req_to_sockfd(r),(struct sockaddr*)&local,&l)!=0)return false;
 return is_ap_address(&local,l,info.ip.addr);
}
static esp_err_t resp(httpd_req_t *r,const char *msg){
 httpd_resp_set_type(r,"text/plain; charset=utf-8");
 return httpd_resp_sendstr(r,msg);
}
#include "update.h"
static esp_err_t handler(httpd_req_t *r){
 if(r->method==HTTP_GET){
  const uint8_t *b=web,*e=web_end;
  if(!strcmp(r->uri,"/pdf.mjs")){b=pdf;e=pdf_end;}
  if(!strcmp(r->uri,"/worker.mjs")){b=worker;e=worker_end;}
  httpd_resp_set_hdr(r,"Content-Encoding","gzip");
  httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
  httpd_resp_set_hdr(r,"Cache-Control",b==web?"no-store":"max-age=86400");
  httpd_resp_set_type(r,b==web?"text/html; charset=utf-8":"text/javascript");
  return httpd_resp_send(r,(const char*)b,e-b);
 }
 char pass[24]={0};
 if(httpd_req_get_hdr_value_str(r,"X-Print-Key",pass,sizeof pass)!=ESP_OK||strcmp(pass,pin))
  return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"PIN");
 if(!strcmp(r->uri,"/update"))return update(r);
 if(!strcmp(r->uri,"/state"))return report(r,from_ap(r));
 if(!strcmp(r->uri,"/scan")){
  if(!from_ap(r))return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"AP required");
  return list_networks(r);
 }
 bool store=!strcmp(r->uri,"/runtime");
 if(store&&(!from_ap(r)||r->content_len!=HP_BYTES||hp_installed()))
  return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"hotspot only / invalid size / already stored");
 bool cfg=!strcmp(r->uri,"/wifi");
 if(cfg&&!from_ap(r))return resp(r,"请先连接设备热点");
 size_t n=r->content_len;
 if(n<1||n>(cfg?512:6*1024*1024))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"size");
 uint8_t *data=heap_caps_malloc(n+1,MALLOC_CAP_SPIRAM);
 if(!data)return resp(r,"内存不足，请等上一页完成");
 for(size_t i=0;i<n;){
  int k=httpd_req_recv(r,(char*)data+i,n-i);
  if(k<=0){free(data);return ESP_FAIL;}
  i+=k;
 }
 data[n]=0;
 if(store){
  bool saved=hp_store(data,n);free(data);
  return resp(r,saved?"启动文件校验通过并已保存":"校验或写入失败，请检查 1020 文件");
 }
 if(cfg){
  cJSON *obj=cJSON_Parse((char*)data);free(data);
  const char *s=cJSON_GetStringValue(cJSON_GetObjectItem(obj,"s")),*p=cJSON_GetStringValue(cJSON_GetObjectItem(obj,"p"));
  wifi_config_t c={0};
  bool ok=s&&p&&strlen(s)>0&&strlen(s)<=32&&strlen(p)>=8&&strlen(p)<=63;
  if(ok){
   memcpy(c.sta.ssid,s,strlen(s));memcpy(c.sta.password,p,strlen(p));
   c.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;
   xSemaphoreTake(config_lock,portMAX_DELAY);trying=false;online=linked=false;esp_wifi_disconnect();
   ok=esp_wifi_set_config(WIFI_IF_STA,&c)==ESP_OK;
   reason=0;start_sec=seconds();trying=ok;if(ok)esp_wifi_connect();xSemaphoreGive(config_lock);
  }
  cJSON_Delete(obj);
  return resp(r,ok?"配置已保存，请等待局域网地址出现":"请检查网络名称与密码长度");
 }
 if(n>320&&!memcmp(data,"\033%-12345X@PJL JOB",17)&&!memcmp(data+n-9,"\033%-12345X",9)&&web_submit(data,n))
   return resp(r,"已提交，请等候 USB 传输完成");
 free(data);return resp(r,"未提交，请检查打印机是否就绪或文件格式是否正确");
}
void app_main(void){
 ESP_ERROR_CHECK(nvs_flash_init());
 ESP_ERROR_CHECK(esp_netif_init());ESP_ERROR_CHECK(esp_event_loop_create_default());
 ap=esp_netif_create_default_wifi_ap();sta=esp_netif_create_default_wifi_sta();
 wifi_init_config_t w=WIFI_INIT_CONFIG_DEFAULT();ESP_ERROR_CHECK(esp_wifi_init(&w));
 config_lock=xSemaphoreCreateMutex();
 ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,IP_EVENT_STA_LOST_IP,event,NULL));
 ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,event,NULL));
 ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,event,NULL));
 ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
 credentials();extern void hp_init(void);hp_init();
 wifi_config_t a={.ap={.max_connection=4,.authmode=WIFI_AUTH_WPA2_PSK,.channel=6}};
 strcpy((char*)a.ap.ssid,apname);strcpy((char*)a.ap.password,hotkey);
 wifi_config_t old={0};esp_wifi_get_config(WIFI_IF_AP,&old);
 if(memcmp(old.ap.ssid,a.ap.ssid,sizeof a.ap.ssid)||memcmp(old.ap.password,a.ap.password,sizeof a.ap.password))
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&a));
 ESP_ERROR_CHECK(esp_wifi_start());esp_wifi_set_ps(WIFI_PS_NONE);
 wifi_config_t s={0};esp_wifi_get_config(WIFI_IF_STA,&s);trying=s.sta.ssid[0]!=0;
 ESP_ERROR_CHECK(xTaskCreate(connect_loop,"join",4096,NULL,2,NULL)==pdPASS?ESP_OK:ESP_ERR_NO_MEM);
 httpd_config_t h=HTTPD_DEFAULT_CONFIG();h.stack_size=12288;h.max_uri_handlers=12;h.lru_purge_enable=true;h.recv_wait_timeout=15;
 httpd_handle_t server;ESP_ERROR_CHECK(httpd_start(&server,&h));
 const char *urls[]={"/","/pdf.mjs","/worker.mjs","/wifi","/state","/print","/scan","/runtime","/update"};
 for(int i=0;i<sizeof urls/sizeof urls[0];i++){
  httpd_uri_t route={.uri=urls[i],.method=i<3?HTTP_GET:HTTP_POST,.handler=handler};
  ESP_ERROR_CHECK(httpd_register_uri_handler(server,&route));
 }
 for(int i=0;i<8;i++){
  ESP_LOGI("LAN","PrintBridge HTTP ready, heap PSRAM %u, host starts in %ds",(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),8-i);
  vTaskDelay(1000);
 }
 start_printer();
 extern bool start_ipp(void);
 extern void advertise(bool);
 bool live=start_ipp();
 vTaskDelay(pdMS_TO_TICKS(1500));
 confirm_start(live);
 for(;;){
  int mode=status();
  if(live)advertise(mode==2||mode==3||mode==6);
  vTaskDelay(pdMS_TO_TICKS(1000));
 }
}
