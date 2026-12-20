#include <cups/cups.h>
#include <cups/raster.h>
#include <cups/pwg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
 cups_raster_t *r=cupsRasterOpen(1,atoi(argv[1])?CUPS_RASTER_WRITE_APPLE:CUPS_RASTER_WRITE_PWG);
 cups_page_header2_t h;
 if(!cupsRasterInitPWGHeader(&h,pwgMediaForPWG("iso_a4_210x297mm"),argv[2],300,300,"one-sided",NULL))return 1;
 fprintf(stderr,"%dx%d, %d\n",h.cupsWidth,h.cupsHeight,h.cupsBytesPerLine);
 unsigned char *b=malloc(h.cupsBytesPerLine);
 for(int page=0;page<2;page++){
  h.cupsInteger[0]=2;
  if(!cupsRasterWriteHeader2(r,&h))return 2;
  for(int y=0;y<h.cupsHeight;y++){
   int mono=!strcmp(argv[2],"black_1");
   memset(b,mono?0:255,h.cupsBytesPerLine);
   if(y>=100+100*page&&y<150+100*page)memset(b+(mono?10:80),mono?255:0,mono?16:128);
   if(!cupsRasterWritePixels(r,b,h.cupsBytesPerLine))return 3;
  }
 }
 cupsRasterClose(r);return 0;
}
