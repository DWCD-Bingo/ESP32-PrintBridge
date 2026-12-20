#pragma once
// A dual-stack listening socket can return ::ffff:192.168.4.1 for an IPv4 client.
static bool is_ap_address(const struct sockaddr_storage *addr,socklen_t len,uint32_t target){
 if(!target)return false;
 if(addr->ss_family==AF_INET && len>=sizeof(struct sockaddr_in)){
  struct sockaddr_in a; memcpy(&a,addr,sizeof a);
  return a.sin_addr.s_addr==target;
 }
 if(addr->ss_family==AF_INET6 && len>=sizeof(struct sockaddr_in6)){
  struct sockaddr_in6 a; memcpy(&a,addr,sizeof a);
  const uint8_t prefix[12]={0,0,0,0,0,0,0,0,0,0,255,255};
  const uint8_t *p=(const uint8_t*)&a.sin6_addr;
  return !memcmp(p,prefix,12)&&!memcmp(p+12,&target,4);
 }
 return false;
}
