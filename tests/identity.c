#include "../main/identity.h"
#include <assert.h>
#include <stdio.h>
static bool read_fields(printer_id_t *id,const char *str){
 uint8_t b[1024]={0};size_t n=strlen(str)+2;
 assert(n<1024);b[0]=n>>8;b[1]=n;memcpy(b+2,str,n-2);
 return parse_id(id,b,n);
}
int main(void){
 printer_id_t id;
 assert(read_fields(&id,"MFG:HP;MDL:HP LaserJet 1020;CMD:ZJS;SN:secret;FWVER:2008;"));
 assert(id.started&&!strcmp(id.make,"HP")&&!strcmp(id.model,"HP LaserJet 1020")&&!strcmp(id.commands,"ZJS"));
 assert(read_fields(&id,"Manufacturer:Canon;Model:Test;COMMAND SET:CAPT;SERN:secret;"));
 assert(!id.started&&!strcmp(id.commands,"CAPT")&&!strcmp(id.model,"Test"));
 assert(!read_fields(&id,"SN:private;VSTATUS:something;"));
 assert(!read_fields(&id,"MODEL:one:SN:private;"));
 assert(!read_fields(&id,""));
 uint8_t all[1025];memset(all,255,sizeof all);
 for(size_t n=0;n<=sizeof all;n++)assert(!parse_id(&id,all,n));
 for(unsigned i=0;i<=65535;i++){
  assert((driver_for(0x03f0,i)==DRIVER_HP1020)==(i==0x2b17));
  assert((driver_for(i,0x2b17)==DRIVER_HP1020)==(i==0x03f0));
 }
 puts("Device ID / unsupported model / firmware flag / bounds OK");
}
