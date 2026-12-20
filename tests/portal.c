#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../main/portal.h"

static size_t query(uint8_t *b,const char *name,uint16_t type){
 size_t p=0;
 memset(b,0,512);
 b[p++]=0x12;b[p++]=0x34;b[p++]=0x01;b[p++]=0x00; // ID, RD query
 b[p++]=0;b[p++]=1;                                  // QDCOUNT=1
 p=12;                                               // zero AN/NS/AR counts
 const char *s=name;
 while(*s){
  const char *dot=strchr(s,'.');
  size_t l=dot?(size_t)(dot-s):strlen(s);
  b[p++]=(uint8_t)l;memcpy(b+p,s,l);p+=l;
  if(!dot)break;
  s=dot+1;
 }
 b[p++]=0;
 b[p++]=(uint8_t)(type>>8);b[p++]=(uint8_t)type;
 b[p++]=0;b[p++]=1;
 return p;
}

int main(void){
 static const uint8_t ip[4]={192,168,4,1};
 uint8_t q[512],r[512];
 size_t n=query(q,"captive.apple.com",1);
 size_t len=portal_dns_reply(q,n,r,sizeof r,ip);
 assert(len==n+16);
 assert(r[0]==0x12&&r[1]==0x34);
 assert(r[2]&0x80);                 // QR
 assert((r[2]&0x01)==1);            // RD preserved
 assert(r[3]==0x80);                // RA, NOERROR
 assert(r[6]==0&&r[7]==1);          // ANCOUNT=1
 assert(r[len-16]==0xC0&&r[len-15]==0x0C);
 assert(r[len-14]==0&&r[len-13]==1);
 assert(r[len-6]==0&&r[len-5]==4);
 assert(!memcmp(r+len-4,ip,4));

 // AAAA gets an empty NOERROR so clients fall back to A quickly.
 n=query(q,"connectivitycheck.gstatic.com",28);
 len=portal_dns_reply(q,n,r,sizeof r,ip);
 assert(len==n&&r[6]==0&&r[7]==0);

 // ANY also resolves to the hotspot.
 n=query(q,"example.com",255);
 len=portal_dns_reply(q,n,r,sizeof r,ip);
 assert(len==n+16);

 // Responses, non-standard opcodes and truncated packets are ignored.
 n=query(q,"a.example",1);q[2]|=0x80;
 assert(portal_dns_reply(q,n,r,sizeof r,ip)==0);
 n=query(q,"a.example",1);q[2]|=0x28; // opcode 5
 assert(portal_dns_reply(q,n,r,sizeof r,ip)==0);
 n=query(q,"a.example",1);
 assert(portal_dns_reply(q,n-2,r,sizeof r,ip)==0);
 assert(portal_dns_reply(q,8,r,sizeof r,ip)==0);
 assert(portal_dns_reply(q,n,r,16,ip)==0);

 // Root-label question (".", type A) is still answerable.
 uint8_t root[17]={0xaa,0xbb,0x01,0,0,1,0,0,0,0,0,0,0,0,1,0,1};
 len=portal_dns_reply(root,sizeof root,r,sizeof r,ip);
 assert(len==sizeof root+16&&r[7]==1&&!memcmp(r+len-4,ip,4));

 puts("portal DNS builder OK");
 return 0;
}
