#pragma once
#include <stdint.h>
// Matching a VID/PID is deliberately separate from parsing device-supplied text.
typedef enum { DRIVER_NONE, DRIVER_HP1020 } driver_id_t;
static inline driver_id_t driver_for(uint16_t vid,uint16_t pid){
 if(vid==0x03f0 && pid==0x2b17)return DRIVER_HP1020;
 return DRIVER_NONE;
}
