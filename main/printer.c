// One task owns the printer, including asynchronous USB completion and removal.
#include <string.h>
#include "usb/usb_host.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "identity.h"
#include <stdatomic.h>
static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
static usb_report_t device,shared;
static void stage(const char *msg){
 device.stage=msg;
 portENTER_CRITICAL(&guard);shared=device;portEXIT_CRITICAL(&guard);
}
void get_report(usb_report_t *out){
 portENTER_CRITICAL(&guard);*out=shared;portEXIT_CRITICAL(&guard);
}
const char *printer_name(void){
 usb_report_t current;get_report(&current);
 switch(driver_for(current.vendor,current.product)){
  case DRIVER_HP1020:return "HP LaserJet 1020 Plus";
  case DRIVER_HP1018:return "HP LaserJet 1018";
  case DRIVER_HP1022:return "HP LaserJet 1022";
  default:return "PrintBridge USB Printer";
 }
}
static usb_host_client_handle_t cl;
static usb_device_handle_t dev;
static usb_transfer_t *x;
static int addr,iface,ep;
static bool done,removed,claimed,pending;
static QueueHandle_t queue;
#include "esp_random.h"
typedef struct { uint8_t *p; size_t n; unsigned ticket; } page_t;
#define RECENT_WEB 8
static atomic_int web_done[RECENT_WEB];
static unsigned next_web;
static void web_finish(unsigned ticket,bool ok){
 if(ticket)web_done[next_web++%RECENT_WEB]=ok?(int)ticket:-(int)ticket;
}
int web_result(unsigned i){return i<RECENT_WEB?web_done[i]:0;}
enum {OFF,START,READY,PRINT,FAIL,WRONG,SENT,NEED_DATA};
static atomic_int state;
static atomic_int submitted;
int status(void){ return state; }
int jobs(void){return submitted;}
static bool enqueue(uint8_t *p,size_t n,unsigned ticket){
 int prev=state;
 if((prev!=READY&&prev!=SENT)||!queue||!atomic_compare_exchange_strong(&state,&prev,PRINT))return false;
 page_t pg={p,n,ticket};
 if(xQueueSend(queue,&pg,0)!=pdTRUE){state=FAIL;return false;}
 return true;
}
bool submit(uint8_t *p,size_t n){return enqueue(p,n,0);}
unsigned submit_web_page(uint8_t *p,size_t n){
 unsigned ticket;
 bool repeat;
 do{
  ticket=esp_random()&0x7fffffff;
  repeat=ticket==0;
  for(int i=0;i<RECENT_WEB;i++)if(abs(web_done[i])==(int)ticket)repeat=true;
 }while(repeat);
 return enqueue(p,n,ticket)?ticket:0;
}
static void host(void *arg){
 for(;;){uint32_t ev=0;usb_host_lib_handle_events(portMAX_DELAY,&ev);}
}
static void client(const usb_host_client_event_msg_t *m,void *arg){
 if(m->event==USB_HOST_CLIENT_EVENT_NEW_DEV&&!dev)addr=m->new_dev.address;
 if(m->event==USB_HOST_CLIENT_EVENT_DEV_GONE && m->dev_gone.dev_hdl==dev)removed=true;
}
static void complete(usb_transfer_t *t){pending=false;done=true;}
static bool transfer(bool ctrl,int len){
 done=false;x->num_bytes=len;x->bEndpointAddress=ctrl?0:ep;
 esp_err_t e=ctrl?usb_host_transfer_submit_control(cl,x):usb_host_transfer_submit(x);
 if(e!=ESP_OK)return false;
 pending=true;
 int64_t limit=esp_timer_get_time()+30000000;
 while(!done&&!removed && esp_timer_get_time()<limit)usb_host_client_handle_events(cl,20);
 return done&&!removed&&x->status==USB_TRANSFER_STATUS_COMPLETED&&(ctrl||x->actual_num_bytes==len);
}
static bool sendbytes(const uint8_t *p,size_t n){
 while(n){
  int k=n>4096?4096:n;memcpy(x->data_buffer,p,k);
  if(!transfer(false,k))return false;
  n-=k;p+=k;
 }
 return true;
}
static int identify(void){
 memset(x->data_buffer,0,4096);
 usb_setup_packet_t *s=(void*)x->data_buffer;
 s->bmRequestType=0xa1;s->wIndex=(uint16_t)(iface<<8);s->wLength=1024;
 if(!transfer(true,1032)||x->actual_num_bytes<=10)return -1;
 if(!parse_id(&device.id,x->data_buffer+8,x->actual_num_bytes-8))return -1;
 return device.id.started?1:0;
}
static const char *fw_stage(driver_id_t d){
 switch(d){
  case DRIVER_HP1018:return "发送 HP LaserJet 1018 启动文件";
  case DRIVER_HP1020:return "发送 HP LaserJet 1020 启动文件";
  default:return "发送打印机启动文件";
 }
}
static int prepare(int id,driver_id_t d){
 if(id<0){stage("设备未返回有效标识，请检查 USB 线和电源");return FAIL;}
 const driver_entry_t *e=driver_lookup(d);
 if(!e){stage("未适配，仅识别，不发送打印数据");return WRONG;}
 if(e->needs_fw&&id==0){
  if(!hp_installed(d)){stage("需要下载打印机官方驱动");return NEED_DATA;}
  stage(fw_stage(d));
  uint8_t *fw=hp_copy(d,e->fw_bytes);
  if(!fw){stage("启动文件已更换或内存不足");return hp_installed(d)?FAIL:NEED_DATA;}
  bool sent=sendbytes(fw,e->fw_bytes);
  free(fw);
  if(!sent){stage("启动文件传输失败");return FAIL;}
  stage("等待打印机启动，约 42 秒");
  int64_t until=esp_timer_get_time()+42000000;
  while(!removed&&esp_timer_get_time()<until)usb_host_client_handle_events(cl,100);
  if(removed||identify()!=1){stage("未检测到 FWVER，请检查供电后重新上电");return FAIL;}
 }
 stage("打印机就绪");return READY;
}
static int init_device(int a){
 device=(usb_report_t){.iface=-1};stage("读取 USB 描述符");
 if(usb_host_device_open(cl,a,&dev)!=ESP_OK)return OFF;
 const usb_device_desc_t *d; const usb_config_desc_t *cfg;
 if(usb_host_get_device_descriptor(dev,&d)!=ESP_OK)return FAIL;
 ESP_LOGI("USB","%04x:%04x",d->idVendor,d->idProduct);
 device.vendor=d->idVendor;device.product=d->idProduct;stage("读取 USB 接口");
 if(usb_host_get_active_config_descriptor(dev,&cfg)!=ESP_OK)return FAIL;
 for(int i=0;i<cfg->bNumInterfaces&&!ep;i++){
  int pos=0;const usb_intf_desc_t *it=usb_parse_interface_descriptor(cfg,i,0,&pos);
  if(!it||it->bInterfaceClass!=7||it->bInterfaceSubClass!=1)continue;
  for(int k=0;k<it->bNumEndpoints;k++){
   int off=pos;
   const usb_ep_desc_t *p=usb_parse_endpoint_descriptor_by_index(it,k,cfg->wTotalLength,&off);
   if(!p||(p->bmAttributes&3)!=2)continue;
   if(p->bEndpointAddress&128)device.in=p->bEndpointAddress;
   else {ep=device.out=p->bEndpointAddress;iface=device.iface=i;device.proto=it->bInterfaceProtocol;}
  }
 }
 if(!ep){stage("未找到标准 USB 打印接口或输出端点");return WRONG;}
 stage("申请打印接口");
 if(usb_host_interface_claim(cl,dev,iface,0)!=ESP_OK)return FAIL;
 claimed=true;
 stage("分配 USB 缓冲区");
 if(usb_host_transfer_alloc(4096,0,&x)!=ESP_OK)return FAIL;
 x->device_handle=dev;x->callback=complete;
 stage("读取 IEEE 1284 标识");
 int id=identify();
 if(!supported(&device)){stage("未适配，仅识别，不发送打印数据");return WRONG;}
 return prepare(id,driver_for(device.vendor,device.product));
}
static bool detach(void){
 // A transfer belongs to the host until its completion callback has run.
 if(pending)return false;
 if(claimed){
  if(usb_host_interface_release(cl,dev,iface)!=ESP_OK)return false;
  claimed=false;
 }
 if(x){if(usb_host_transfer_free(x)!=ESP_OK)return false;x=NULL;}
 if(usb_host_device_close(cl,dev)!=ESP_OK)return false;
 dev=NULL;removed=false;ep=iface=0;device=(usb_report_t){.iface=-1};
 stage("已断开，等待重新连接");
 uint8_t addrs[4];int count=0;
 if(usb_host_device_addr_list_fill(4,addrs,&count)==ESP_OK&&count>0)addr=addrs[0];
 return true;
}
static void printer(void *arg){
 stage("启动 USB 主机");
 usb_host_config_t hc={.intr_flags=ESP_INTR_FLAG_LEVEL1};
 if(usb_host_install(&hc)!=ESP_OK){stage("USB 主机初始化失败");state=FAIL;vTaskDelete(NULL);return;}
 if(xTaskCreate(host,"host",4096,NULL,4,NULL)!=pdPASS){stage("USB 主机任务创建失败");state=FAIL;vTaskDelete(NULL);return;}
 usb_host_client_config_t cc={.max_num_event_msg=6,.async={.client_event_callback=client}};
 ESP_ERROR_CHECK(usb_host_client_register(&cc,&cl));
 stage("等待 USB 打印机");
 for(;;){
  usb_host_client_handle_events(cl,10);
  if(removed){
   state=OFF;
   page_t orphan;
   if(xQueueReceive(queue,&orphan,0)){web_finish(orphan.ticket,false);free(orphan.p);}
   if(!detach()){vTaskDelay(pdMS_TO_TICKS(30));continue;}
  }
  if(addr&&!dev){int a=addr;addr=0;state=START;state=init_device(a);}
  if(state==NEED_DATA&&!removed){
   driver_id_t d=driver_for(device.vendor,device.product);
   const driver_entry_t *e=driver_lookup(d);
   if(e&&(!e->needs_fw||hp_installed(d))){state=START;state=prepare(identify(),d);}
  }
  page_t pg;
  if(xQueueReceive(queue,&pg,0)){
   bool ok=state==PRINT&&sendbytes(pg.p,pg.n);
   free(pg.p);if(ok)submitted++;
   stage(ok?"上一页已传至 USB":"USB 传输失败");state=ok?SENT:FAIL;web_finish(pg.ticket,ok);
  }
 }
}
void start_printer(void){
 queue=xQueueCreate(1,sizeof(page_t));
 if(!queue||xTaskCreate(printer,"printer",6144,NULL,3,NULL)!=pdPASS){state=FAIL;stage("打印队列或任务创建失败");}
}
