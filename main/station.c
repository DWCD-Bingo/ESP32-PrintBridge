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
extern unsigned web_submit(uint8_t*,size_t);
extern int status(void),jobs(void);
extern void start_printer(void);
#define ASSET(x) extern const uint8_t x[] asm("_binary_"#x"_gz_start"), x##_end[] asm("_binary_"#x"_gz_end")
ASSET(web); ASSET(pdf); ASSET(worker);
extern const uint8_t coffee_start[] asm("_binary_bingo_wechat_jpg_start");
extern const uint8_t coffee_end[] asm("_binary_bingo_wechat_jpg_end");
static esp_netif_t *sta,*ap;
static volatile bool portal_dns_ok;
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
#include "portal.h"
// Captive portal: resolve every A query to the softAP address and bounce any
// other GET on the hotspot interface to the setup page. Phones and PCs that
// join the hotspot then open the page automatically.
static void portal_dns(void *arg){
 esp_netif_ip_info_t info={0};uint32_t ip=0;
 for(int i=0;i<50&&!ip;i++){
  if(esp_netif_get_ip_info(ap,&info)==ESP_OK)ip=info.ip.addr;
  if(!ip)vTaskDelay(pdMS_TO_TICKS(100));
 }
 if(!ip)ip=inet_addr("192.168.4.1");
 int fd;
 while((fd=socket(AF_INET,SOCK_DGRAM,0))<0)vTaskDelay(pdMS_TO_TICKS(5000));
 struct sockaddr_in sa={.sin_family=AF_INET,.sin_port=htons(53),.sin_addr.s_addr=ip};
 bool bound=false;
 for(unsigned i=0;!bound;i++){
  if(bind(fd,(struct sockaddr*)&sa,sizeof sa)==0){bound=true;break;}
  vTaskDelay(pdMS_TO_TICKS(i<25?200:5000));
 }
 portal_dns_ok=true;
 ESP_LOGI("LAN","captive portal DNS ready");
 uint8_t q[512],r[512],ipb[4];memcpy(ipb,&ip,4);
 for(;;){
  struct sockaddr_in from;socklen_t fl=sizeof from;
  int n=recvfrom(fd,q,sizeof q,0,(struct sockaddr*)&from,&fl);
  if(n<=0)continue;
  size_t len=portal_dns_reply(q,(size_t)n,r,sizeof r,ipb);
  if(len)sendto(fd,r,len,0,(struct sockaddr*)&from,fl);
 }
}
static void portal_start(void){
 if(xTaskCreate(portal_dns,"portal",4096,NULL,1,NULL)!=pdPASS)ESP_LOGW("LAN","captive portal task failed");
}
static esp_err_t portal_redirect(httpd_req_t *r){
 if(from_ap(r)){
  httpd_resp_set_status(r,"302 Found");
  httpd_resp_set_hdr(r,"Location","http://192.168.4.1/");
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  httpd_resp_set_type(r,"text/html; charset=utf-8");
  return httpd_resp_sendstr(r,"<!doctype html><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"0;url=http://192.168.4.1/\"><a href=\"http://192.168.4.1/\">打开 ESP32-PrintBridge 配网页面</a>");
 }
 return httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"not found");
}
static esp_err_t resp(httpd_req_t *r,const char *msg){
 httpd_resp_set_type(r,"text/plain; charset=utf-8");
 return httpd_resp_sendstr(r,msg);
}
#include "update.h"
// Serve the original JPEG only on demand, independently of the print canvas.
static esp_err_t coffee_image(httpd_req_t *r){
 httpd_resp_set_type(r,"image/jpeg");
 httpd_resp_set_hdr(r,"Cache-Control","private, max-age=86400");
 return httpd_resp_send(r,(const char *)coffee_start,coffee_end-coffee_start);
}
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
 if(!strcmp(r->uri,"/ota_online")){
  char url[256]={0},msg[200]={0};
  bool started=false;
  if(!online)snprintf(msg,sizeof msg,"请先连接可上网的家庭 Wi-Fi（板子热点本身不能联网，离线时可在下方手动上传 .ota）");
  else if(r->content_len>=sizeof url)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"url");
  else{
   size_t n=r->content_len;
   for(size_t k=0;k<n;){
    int x=httpd_req_recv(r,url+k,n-k);
    if(x<=0)return ESP_FAIL;
    k+=x;
   }
   while(n>0&&(url[n-1]=='\n'||url[n-1]=='\r'||url[n-1]==' '||url[n-1]=='\t'))url[--n]=0;
   char *p=url;while(*p==' '||*p=='\t')p++;
   extern bool ota_start(const char*,char*,size_t);
   started=ota_start(*p?p:NULL,msg,sizeof msg);
  }
  cJSON *o=cJSON_CreateObject();
  cJSON_AddBoolToObject(o,"ok",started);
  cJSON_AddStringToObject(o,"msg",msg);
  return json_reply(r,o);
 }
 if(!strcmp(r->uri,"/driver_cancel")){
  xSemaphoreTake(config_lock,portMAX_DELAY);
  bool canceled=auto_set(NULL);
  xSemaphoreGive(config_lock);
  return resp(r,canceled?"已取消待下载任务":"未能取消，请重试");
 }
 if(!strcmp(r->uri,"/driver")){
  char key[16]={0},msg[180]={0};
  bool ok=false;
  if(r->content_len>=sizeof key)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"model");
  if(r->content_len>0){
   int k=0;
   while(k<r->content_len){
    int got=httpd_req_recv(r,key+k,r->content_len-k);
    if(got<=0)return ESP_FAIL;
    k+=got;
   }
   while(k>0&&(key[k-1]=='\n'||key[k-1]=='\r'||key[k-1]==' '))key[--k]=0;
  }
  const driver_entry_t *d=driver_from_key(key);
  unsigned generation=0;
  if(!d)snprintf(msg,sizeof msg,"请先选择要下载驱动的打印机品牌和型号");
  else if(d->needs_fw&&!online)snprintf(msg,sizeof msg,"开发板尚未接入可上网的 Wi-Fi，请先完成配网；或连板子热点后手动导入本地文件");
  else{
   xSemaphoreTake(config_lock,portMAX_DELAY);
   ok=!d->needs_fw||auto_set(d->key);
   if(ok&&d->needs_fw)generation=auto_generation;
   xSemaphoreGive(config_lock);
   snprintf(msg,sizeof msg,"%s",!ok?"无法保存下载任务":generation?"已加入下载队列":"该型号无需下载");

  }
  cJSON *o=cJSON_CreateObject();
  cJSON_AddBoolToObject(o,"ok",ok);
  cJSON_AddStringToObject(o,"msg",msg);
  cJSON_AddNumberToObject(o,"generation",generation);
  cJSON_AddStringToObject(o,"key",d?d->key:"");
  return json_reply(r,o);
 }
 if(!strcmp(r->uri,"/state"))return report(r,from_ap(r));
 if(!strcmp(r->uri,"/scan")){
  if(!from_ap(r))return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"AP required");
  return list_networks(r);
 }
 bool store=!strcmp(r->uri,"/runtime");
 const driver_entry_t *model=NULL;
 if(store){
  char mk[16]={0};
  if(httpd_req_get_hdr_value_str(r,"X-Print-Model",mk,sizeof mk)==ESP_OK)model=driver_from_key(mk);
  if(!from_ap(r)||!model||!model->needs_fw||r->content_len!=model->fw_bytes||hp_installed(model->id))
   return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"hotspot only / unknown model / invalid size / already stored");
 }
 bool cfg=!strcmp(r->uri,"/wifi");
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
  xSemaphoreTake(config_lock,portMAX_DELAY);
  bool saved=auto_set(NULL)&&hp_store(model->id,data,n);
  xSemaphoreGive(config_lock);free(data);
  char m[180]={0};
  if(saved)snprintf(m,sizeof m,"%s %s 官方驱动校验通过并已保存",model->brand,model->model);
  return resp(r,saved?m:"校验或写入失败，请检查所选型号的驱动文件");
 }
 if(cfg){
  cJSON *obj=cJSON_Parse((char*)data);free(data);
  const char *s=cJSON_GetStringValue(cJSON_GetObjectItem(obj,"s")),*p=cJSON_GetStringValue(cJSON_GetObjectItem(obj,"p"));
  const char *ak=cJSON_GetStringValue(cJSON_GetObjectItem(obj,"auto"));
  wifi_config_t c={0};
  bool ok=s&&p&&strlen(s)>0&&strlen(s)<=32&&strlen(p)>=8&&strlen(p)<=63;
  if(ok){
   memcpy(c.sta.ssid,s,strlen(s));memcpy(c.sta.password,p,strlen(p));
   c.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;
   xSemaphoreTake(config_lock,portMAX_DELAY);
   ok=change_wifi(&c);
   bool consent_ok=!ok||auto_set(ak);
   xSemaphoreGive(config_lock);
   if(!consent_ok){cJSON_Delete(obj);return resp(r,"已提交网络配置，但未能更新自动下载设置，请重新保存");}
  }
  cJSON_Delete(obj);
  return resp(r,ok?"配置已保存，请等待局域网地址出现":"未能保存网络，请核对名称、密码长度及设备存储空间");
 }
 if(n>320&&!memcmp(data,"\033%-12345X@PJL JOB",17)&&!memcmp(data+n-9,"\033%-12345X",9)){
  unsigned ticket=web_submit(data,n);
  if(ticket){
   char receipt[96];snprintf(receipt,sizeof receipt,"已提交 #%u，请等候 USB 传输完成",ticket);
   return resp(r,receipt);
  }
 }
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
 recover_wifi_on_boot();
 auto_init();
 auto_worker=xTaskCreate(auto_loop,"auto",8192,NULL,2,NULL)==pdPASS;
 if(!auto_worker)ESP_LOGW("LAN","auto driver task failed");
 wifi_config_t a={.ap={.max_connection=4,.authmode=WIFI_AUTH_WPA2_PSK,.channel=6}};
 strcpy((char*)a.ap.ssid,apname);strcpy((char*)a.ap.password,hotkey);
 wifi_config_t old={0};esp_wifi_get_config(WIFI_IF_AP,&old);
 if(memcmp(old.ap.ssid,a.ap.ssid,sizeof a.ap.ssid)||memcmp(old.ap.password,a.ap.password,sizeof a.ap.password))
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&a));
 ESP_ERROR_CHECK(esp_wifi_start());esp_wifi_set_ps(WIFI_PS_NONE);
 wifi_config_t s={0};esp_wifi_get_config(WIFI_IF_STA,&s);trying=s.sta.ssid[0]!=0;
 ESP_ERROR_CHECK(xTaskCreate(connect_loop,"join",4096,NULL,2,NULL)==pdPASS?ESP_OK:ESP_ERR_NO_MEM);
 httpd_config_t h=HTTPD_DEFAULT_CONFIG();h.stack_size=16384;h.max_uri_handlers=16;h.lru_purge_enable=true;h.recv_wait_timeout=15;h.uri_match_fn=httpd_uri_match_wildcard;
 httpd_handle_t server;ESP_ERROR_CHECK(httpd_start(&server,&h));
 const char *urls[]={"/","/pdf.mjs","/worker.mjs","/wifi","/state","/print","/scan","/runtime","/update","/driver","/ota_online","/driver_cancel"};
 for(int i=0;i<sizeof urls/sizeof urls[0];i++){
  httpd_uri_t route={.uri=urls[i],.method=i<3?HTTP_GET:HTTP_POST,.handler=handler};
  ESP_ERROR_CHECK(httpd_register_uri_handler(server,&route));
 }
 httpd_uri_t coffee={.uri="/bingo-wechat.jpg",.method=HTTP_GET,.handler=coffee_image};
 ESP_ERROR_CHECK(httpd_register_uri_handler(server,&coffee));
 httpd_uri_t portal={.uri="/*",.method=HTTP_GET,.handler=portal_redirect};
 ESP_ERROR_CHECK(httpd_register_uri_handler(server,&portal));
 portal_start();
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
