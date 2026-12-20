#include "esp_timer.h"
#include "freertos/semphr.h"
#include "esp_ota_ops.h"
static volatile bool online,trying,linked;
static volatile unsigned lost,dhcp_retries;
static volatile unsigned reason,start_sec;
static SemaphoreHandle_t config_lock;
static unsigned seconds(void){return esp_timer_get_time()/1000000;}
static void event(void *ctx,esp_event_base_t base,int32_t id,void *p){
 if(base==IP_EVENT && id==IP_EVENT_STA_GOT_IP){
  online=linked=true;reason=0;
  ip_event_got_ip_t *got=p;
  ESP_LOGI("LAN","Home IP " IPSTR,IP2STR(&got->ip_info.ip));
 }else if(base==IP_EVENT){online=false;linked=false;}
 else if(id==WIFI_EVENT_STA_CONNECTED){linked=true;reason=0;start_sec=seconds();}
 else if(id==WIFI_EVENT_STA_DISCONNECTED){
  if(online)lost++;
  online=linked=false;
  unsigned why=((wifi_event_sta_disconnected_t*)p)->reason;
  if(why!=WIFI_REASON_ASSOC_LEAVE&&why!=WIFI_REASON_AUTH_LEAVE)reason=why;
 }
}
static void connect_loop(void *p){
 for(;;){
  if(xSemaphoreTake(config_lock,pdMS_TO_TICKS(1000))){
   if(trying&&!online&&linked&&seconds()-start_sec>=30){
    dhcp_retries++;start_sec=seconds();
    esp_wifi_disconnect();linked=false;
   }
   if(trying&&!online&&!linked && (!start_sec||seconds()-start_sec>=12)){
    start_sec=seconds();esp_wifi_connect();
   }
   xSemaphoreGive(config_lock);
  }
  vTaskDelay(pdMS_TO_TICKS(1000));
 }
}
static esp_err_t json_reply(httpd_req_t *r,cJSON *obj){
 char *body=cJSON_PrintUnformatted(obj);cJSON_Delete(obj);
 if(!body)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"memory");
 httpd_resp_set_type(r,"application/json");
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 esp_err_t ret=httpd_resp_sendstr(r,body);free(body);return ret;
}
static esp_err_t list_networks(httpd_req_t *r){
 if(!xSemaphoreTake(config_lock,pdMS_TO_TICKS(500)))return httpd_resp_sendstr(r,"null");
 wifi_scan_config_t opts={.scan_type=WIFI_SCAN_TYPE_ACTIVE,.scan_time.active={.min=40,.max=110}};
 esp_err_t e=esp_wifi_scan_start(&opts,true);
 uint16_t n=40;
 wifi_ap_record_t *rows=calloc(n,sizeof(*rows));
 if(e==ESP_OK){
  if(rows)e=esp_wifi_scan_get_ap_records(&n,rows);
  else {esp_wifi_clear_ap_list();e=ESP_ERR_NO_MEM;}
 }
 xSemaphoreGive(config_lock);
 if(e!=ESP_OK){free(rows);return httpd_resp_sendstr(r,"null");}
 cJSON *res=cJSON_CreateArray();
 for(int i=0;i<n;i++){
  const char *name=(char*)rows[i].ssid;
  if(!name[0]||!strcmp(name,apname))continue;
  bool dup=false;
  for(int j=0;j<i;j++)if(!strcmp(name,(char*)rows[j].ssid)){dup=true;break;}
  if(dup)continue;
  cJSON *row=cJSON_CreateObject();
  cJSON_AddStringToObject(row,"ssid",name);
  cJSON_AddNumberToObject(row,"rssi",rows[i].rssi);
  int a=rows[i].authmode;
  cJSON_AddBoolToObject(row,"supported",a==WIFI_AUTH_WPA2_PSK||a==WIFI_AUTH_WPA_WPA2_PSK||a==WIFI_AUTH_WPA2_WPA3_PSK||a==WIFI_AUTH_WPA3_PSK);
  cJSON_AddItemToArray(res,row);
 }
 free(rows);return json_reply(r,res);
}
static esp_err_t report(httpd_req_t *r,bool hotspot){
 esp_netif_ip_info_t ip={0};
 if(online)esp_netif_get_ip_info(sta,&ip);
 wifi_config_t c={0};esp_wifi_get_config(WIFI_IF_STA,&c);
 char addr[24],ssid[33]={0};
 memcpy(ssid,c.sta.ssid,32);
 snprintf(addr,sizeof addr,IPSTR,IP2STR(&ip.ip));
 cJSON *res=cJSON_CreateObject();
 cJSON_AddNumberToObject(res,"state",status());cJSON_AddNumberToObject(res,"jobs",jobs());
 int t[4];extern void metrics(int *);metrics(t);
 cJSON_AddNumberToObject(res,"net_ms",t[0]);
 cJSON_AddNumberToObject(res,"convert_ms",t[1]);
 cJSON_AddNumberToObject(res,"usb_ms",t[2]);
 cJSON_AddBoolToObject(res,"native_busy",t[3]);
 cJSON_AddBoolToObject(res,"ap",hotspot);
 cJSON_AddStringToObject(res,"ip",addr);
 cJSON_AddStringToObject(res,"ssid",ssid);
 const char *phase=ip.ip.addr?"online":!trying?"idle":linked?"dhcp":reason?"retry":"joining";
 cJSON_AddStringToObject(res,"phase",phase);
 diagnostics(res,phase,reason);
 cJSON *diag=cJSON_GetObjectItem(res,"diagnostics");
 if(diag){
  cJSON_AddNumberToObject(diag,"wifiLosses",lost);
  cJSON_AddNumberToObject(diag,"dhcpRetries",dhcp_retries);
  cJSON_AddStringToObject(diag,"partition",esp_ota_get_running_partition()->label);
 }
 cJSON_AddNumberToObject(res,"elapsed",seconds()-start_sec);
 cJSON_AddNumberToObject(res,"reason",reason);
 return json_reply(r,res);
}
