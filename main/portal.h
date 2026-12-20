#pragma once
// Captive portal helper: answer every IPv4 DNS query with the softAP address so
// phones and PCs that join the setup hotspot treat it as a login network and
// open the configuration page on their own. Kept free of ESP-IDF headers so the
// packet builder can be unit-tested on the host.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Returns the reply length written to out, or 0 when the packet must be ignored.
static inline size_t portal_dns_reply(const uint8_t *q,size_t n,uint8_t *out,size_t cap,const uint8_t ip[4]){
 if(!q||!out||!ip||n<12||q[2]&0x80)return 0;          // ignore responses
 if((q[2]&0x78)!=0)return 0;                           // standard query only
 if(q[4]!=0||q[5]!=1)return 0;                         // one question
 size_t p=12;
 while(p<n){
  uint8_t c=q[p];
  if(c==0){p++;break;}
  if((c&0xC0)==0xC0){p+=2;break;}
  if(c>63)return 0;
  p+=(size_t)c+1;
 }
 if(p+4>n)return 0;
 uint16_t qtype=(uint16_t)((q[p]<<8)|q[p+1]);
 size_t qlen=p+4;
 if(qlen+16>cap)return 0;
 memcpy(out,q,qlen);
 out[2]=(uint8_t)(0x84|(q[2]&0x01));                   // QR=1, AA=1, keep RD
 out[3]=0x80;                                          // RA=1, NOERROR
 out[4]=0;out[5]=1;
 out[6]=0;out[7]=0;out[8]=0;out[9]=0;out[10]=0;out[11]=0;
 if(qtype!=1&&qtype!=255)return qlen;                  // AAAA etc: empty NOERROR
 uint8_t *a=out+qlen;
 a[0]=0xC0;a[1]=0x0C;                                  // name pointer to question
 a[2]=0;a[3]=1;                                        // TYPE A
 a[4]=0;a[5]=1;                                        // CLASS IN
 a[6]=0;a[7]=0;a[8]=0;a[9]=60;                         // TTL 60s
 a[10]=0;a[11]=4;
 memcpy(a+12,ip,4);
 out[7]=1;
 return qlen+16;
}
