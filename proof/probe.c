#include <libusb-1.0/libusb.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(int c,char**v){ double secs=c>1?atof(v[1]):6; libusb_context*x; libusb_init(&x);
 libusb_device_handle*h=libusb_open_device_with_vid_pid(x,0x17cc,0xbaff); if(!h){puts("cannot open");return 1;}
 int cfg=-1; libusb_get_configuration(h,&cfg); printf("configuration %d\n",cfg);
 struct libusb_config_descriptor*d; if(!libusb_get_config_descriptor(libusb_get_device(h),0,&d)){ for(int i=0;i<d->bNumInterfaces;i++)for(int a=0;a<d->interface[i].num_altsetting;a++){const struct libusb_interface_descriptor*n=&d->interface[i].altsetting[a];printf("interface %d alt %d class %02x:",n->bInterfaceNumber,n->bAlternateSetting,n->bInterfaceClass);for(int e=0;e<n->bNumEndpoints;e++)printf(" %02x/%s/%d",n->endpoint[e].bEndpointAddress,(n->endpoint[e].bmAttributes&3)==1?"iso":(n->endpoint[e].bmAttributes&3)==2?"bulk":"int",n->endpoint[e].wMaxPacketSize);puts("");} }
 int r; if(cfg!=1){r=libusb_set_configuration(h,1);printf("set configuration: %s\n",libusb_error_name(r));}
 r=libusb_claim_interface(h,0);printf("claim: %s\n",libusb_error_name(r)); if(r)return 1;
 r=libusb_set_interface_alt_setting(h,0,1);printf("alt 1: %s\n",libusb_error_name(r)); if(r)return 1;
 unsigned char b[512]; int n; b[0]=1; r=libusb_bulk_transfer(h,0x01,b,1,&n,500);printf("ask info: %s\n",libusb_error_name(r));
 for(int k=0;k<5;k++){r=libusb_bulk_transfer(h,0x81,b,64,&n,300); if(!r&&n>=15&&b[0]==1){printf("firmware %d, analog out %d in %d, digital out %d in %d, midi out %d in %d, align %d\n",b[1]|b[2]<<8,b[7],b[8],b[9],b[10],b[11],b[12],b[13]);break;} else printf("ep1: %s %d bytes cmd %d\n",libusb_error_name(r),n,n?b[0]:-1);}
 int leds[]={25,65,16,18,20,22}; for(int i=0;i<6;i++){unsigned char l[2]={leds[i],31};r=libusb_bulk_transfer(h,0x08,l,2,&n,300);} printf("lights on: %s\n",libusb_error_name(r));
 unsigned char s[8][16];int seen[8]={0};int first[8]={0};double t0=now();int packets=0,fail=0,changes=0;
 while(now()-t0<secs){ r=libusb_bulk_transfer(h,0x84,b,512,&n,300); if(r){fail++;if(r!=LIBUSB_ERROR_TIMEOUT){printf("ep4: %s\n",libusb_error_name(r));break;}continue;} packets++;
  for(int o=0;o+16<=n;o+=16){int id=b[o]<<8|b[o+1]; if(id>7)continue; seen[id]++; if(!first[id]){first[id]=1;memcpy(s[id],b+o,16);printf("block %d:",id);for(int i=2;i<16;i++)printf(" %02x",b[o+i]);puts("");}
   else if(id==0){for(int i=0;i<96;i++){int p=s[0][4+i/8]>>(i%8)&1,q=b[o+4+i/8]>>(i%8)&1;if(p!=q&&changes++<200)printf("%.2f button %d %s\n",now()-t0,i,q?"down":"up");}memcpy(s[0],b+o,16);}
   else if(id>1){for(int k=1;k<8;k++){int p=s[id][k*2]<<8|s[id][k*2+1],q=b[o+k*2]<<8|b[o+k*2+1];if(((p-q)>60||(q-p)>60)){if(changes++<200)printf("%.2f knob %d.%d = %d\n",now()-t0,id,k,q);s[id][k*2]=b[o+k*2];s[id][k*2+1]=b[o+k*2+1];}}}
  } }
 printf("%d packets in %.1f s, %d empty\nblocks:",packets,now()-t0,fail);for(int i=0;i<8;i++)printf(" %d",seen[i]);puts("");
 for(int i=0;i<6;i++){unsigned char l[2]={leds[i],0};libusb_bulk_transfer(h,0x08,l,2,&n,300);} libusb_set_interface_alt_setting(h,0,0);libusb_release_interface(h,0);libusb_close(h);libusb_exit(x);return 0;}
