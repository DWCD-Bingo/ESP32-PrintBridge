#include "../main/drivers/known.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 assert(known_match(0x03f0,0x2b17,"","")==&km_hp1020);
 assert(known_match(0x03f0,0x4117,"","")==&km_hp1018);
 assert(known_match(0x03f0,0x002a,"","")==&km_hpp1108);
 assert(known_match(0x04a9,0x2676,"","")==&km_lbp2900);
 assert(known_match(0x04a9,0x176c,"","")==&km_mg2400);
 assert(known_match(0x04f9,0x0040,"","")==&km_hl2200);
 assert(known_match(0x04e8,0x3469,"","")==&km_m2070);
 assert(known_match(0x03f0,0x112a,"","")==&km_hpcp1025);
 assert(known_match(0,0,"HP","HP LaserJet 1018")==&km_hp1018);
 assert(known_match(0,0,"HP","HP LaserJet P1008")==&km_hpp1008);
 assert(known_match(0,0,"HP","HP LaserJet P1005")==&km_hpp1005);
 assert(known_match(0,0,"HP","HP LaserJet M1005 MFP")==&km_hpm1005);
 assert(known_match(0,0,"HP","HP LaserJet 1005 series")==&km_hp1005);
 assert(known_match(0,0,"Samsung","M2070 Series")==&km_m2070);
 assert(known_match(0,0,"Brother","HL-2240D series")==&km_hl2200);
 assert(known_match(0,0,"Canon","LBP2900")==&km_lbp2900);
 assert(known_match(0,0,"EPSON","Stylus Photo R330")==&km_r330);
 assert(known_match(0,0,"Canon","MG2400 series")==&km_mg2400);
 assert(known_match(0,0,"HP","HP LaserJet 1022")==&km_hp1022);
 assert(known_match(0,0,"HP","HP LaserJet 1010")==&km_hp1010);
 assert(known_match(0,0,"HP","HP LaserJet 1320")==&km_hp1320);
 assert(!known_match(0x1234,1,"Foo","Test-1020"));
 assert(known_match(0,0,"Foo","Bar 9999")==NULL);
 assert(known_match(0,0,"","")==NULL);
 assert(!strcmp(known_proto_from_cmd("PCL,PJL"),"PCL（设备声明）"));
 assert(!strcmp(known_proto_from_cmd("CAPT"),"CAPT（设备声明）"));
 assert(!strcmp(known_proto_from_cmd(""),""));
 assert(km_hp1018.status==MODEL_SUPPORTED&&km_hp1022.status==MODEL_SUPPORTED);
 assert(known_match(0x03f0,0x2d17,"","")==&km_hp1022);
 assert(known_match(0x03f0,0x3017,"","")==&km_hp1022);
 puts("known model lookup OK");
 return 0;
}
