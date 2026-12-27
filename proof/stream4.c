// S4 MK1: start-up, lights, and the audio stream in silence. Protocol facts from the Linux caiaq driver.
#include <libusb-1.0/libusb.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define NT 16
#define NP 8
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static libusb_context*x; static libusb_device_handle*h; static atomic_int run=1,pending=0,live=0; static int align_=3; static atomic_int ctl=0,specn=0,ans=-1,stop_=0; static unsigned char spec[64]; static atomic_long e_in,e_out,e_sub,e_pkt; static atomic_int quit_; enum{S=2};
static struct libusb_transfer*in[NT],*out[NT]; static atomic_int busy[NT]; static atomic_long pin,pout,bytesin,errs,bad,outpanic,noout,short_; static int peak[4]; static double firstAt,lastAt; static int dumped;
static void*events(void*p){while(run||pending>0){struct timeval t={0,50000};libusb_handle_events_timeout(x,&t);}return 0;}
static void outdone(struct libusb_transfer*t){int k=(int)(long)t->user_data;pending--;busy[k]=0;if(t->status){errs++;e_out++;}for(int i=0;i<t->num_iso_packets;i++)if(!t->iso_packet_desc[i].status)pout++;}
static int mode=0,shown=0;static long tries=0;static double amp[4]={0,0,0,0},ph=0; static atomic_long subm[16]; static long hist[256];
static void fill(unsigned char*b,int len){for(int i=0;i+16<=len;i+=16){double w=sin(ph);ph+=2*M_PI*440/44100;if(ph>2*M_PI)ph-=2*M_PI;for(int c=0;c<4;c++){int v=(int)(w*amp[c]*8388607);b[i+c*4]=v>>16;b[i+c*4+1]=v>>8;b[i+c*4+2]=v;b[i+c*4+3]=c;}}}
static void indone(struct libusb_transfer*t){ pending--; if(!run||t->status==LIBUSB_TRANSFER_CANCELLED||t->status==LIBUSB_TRANSFER_NO_DEVICE)return; if(t->status){errs++;e_in++;}
 double n=now(); if(!firstAt)firstAt=n; lastAt=n; int k=-1;for(int i=0;i<NT;i++)if(!busy[i]){k=i;break;} int off=0,m=0,lens[NP]={0}; if(k<0)noout++;
 for(int p=0;p<NP;p++){struct libusb_iso_packet_descriptor*d=&t->iso_packet_desc[p]; if(d->status){errs++;e_pkt++;continue;} int l=d->actual_length; unsigned char*b=t->buffer+p*512; if(l){pin++;bytesin+=l; if(l<80)short_++;
   if(dumped<3){dumped++;printf("in %d bytes:",l);for(int i=0;i<32&&i<l;i++)printf(" %02x",b[i]);puts("");}
   if(align_==2)for(int i=0;i+S*4<=l;i+=S*4)for(int s=0;s<S;s++){if((b[i+s]&0x3f)!=((s<<1)|(~((i+s)/(S*4))&1)))bad++;if(b[i+s]&0x80)outpanic++;}
   if(align_==3)for(int i=0;i+4<=l;i+=4){int c=(i/4)%4,v=((signed char)b[i]<<16)|b[i+1]<<8|b[i+2];if(v<0)v=-v;if(v>peak[c])peak[c]=v;if((b[i+3]&0x3f)!=c)bad++;hist[b[i+3]]++;if(b[i+3]&0x80)outpanic++;}
   }
   lens[p]=l;}
 if(k>=0){int tot=0;for(int p=0;p<NP;p++)tot+=lens[p]; if(tot){int o2[NP]={0};
   if(mode==0)for(int p=0;p<NP;p++)o2[p]=lens[p];
   if(mode==1){int q=0;for(int p=0;p<NP;p++)if(lens[p])o2[q++]=lens[p];}
   if(mode==2){int fr=tot/16,done=0;for(int p=0;p<NP;p++){int e=fr*(p+1)/NP;o2[p]=(e-done)*16;done=e;}}
   if(mode==3){static const int at[NP]={7,5,3,1,6,2,4,0};int q=0;for(int p=0;p<NP;p++)if(lens[p])o2[at[q++]]=lens[p];}
   for(int p=0;p<NP;p++){out[k]->iso_packet_desc[p].length=o2[p];if(o2[p])fill(out[k]->buffer+off,o2[p]);off+=o2[p];}
   out[k]->num_iso_packets=NP;out[k]->length=off;busy[k]=1;pending++;tries++;int r=libusb_submit_transfer(out[k]);if(r){pending--;busy[k]=0;errs++;subm[(-r)&15]++;if(shown++<3){printf("refused %d:",r);for(int p=0;p<NP;p++)printf(" %d",o2[p]);puts("");}}}}
 (void)m; pending++; if(libusb_submit_transfer(t)){pending--;errs++;} }
static void*r4(void*p){unsigned char b[512];int n;while(!quit_){int r=libusb_bulk_transfer(h,0x84,b,512,&n,100);if(!r&&n)ctl++;}return 0;}
static void*r1(void*p){unsigned char b[64];int n;while(!quit_){int r=libusb_bulk_transfer(h,0x81,b,64,&n,100);if(!r&&n){if(b[0]==1){memcpy(spec,b,n);specn=n;}else if(b[0]==9)ans=b[1];}}return 0;}
static int cmd(int c,unsigned char*p,int n){unsigned char b[64];b[0]=c;memcpy(b+1,p,n);int m;return libusb_bulk_transfer(h,1,b,n+1,&m,300);}
static int led(int i,int v){unsigned char l[2]={i,v};int n;return libusb_bulk_transfer(h,8,l,2,&n,150);}
static void lights(const char*w){int ok=0,no=0;double t=now();for(int i=0;i<192;i++){int r=led(i,31);r?no++:ok++;if(no>5)break;}printf("lights %s: %d taken, %d refused, %.0f ms\n",w,ok,no,(now()-t)*1000);}
int main(int c,char**v){double secs=c>1?atof(v[1]):6;for(int i=0;i<4&&i+2<c;i++)amp[i]=atof(v[i+2]);if(getenv("MODE"))mode=atoi(getenv("MODE"));libusb_init(&x);h=libusb_open_device_with_vid_pid(x,0x17cc,0xbaff);if(!h)return puts("cannot open"),1;int cfg;libusb_get_configuration(h,&cfg);if(cfg!=1)libusb_set_configuration(h,1);if(libusb_claim_interface(h,0)||libusb_set_interface_alt_setting(h,0,1))return puts("cannot claim"),1;
 unsigned char b[8];pthread_t t,p4,p1;pthread_create(&p4,0,r4,0);pthread_create(&p1,0,r1,0);cmd(1,b,0);for(int i=0;i<100&&!specn;i++)usleep(10000);printf("spec:");for(int i=0;i<specn;i++)printf(" %02x",spec[i]);puts("");if(specn>=15)align_=spec[14];printf("layout %d\n",align_);
 unsigned char a[3]={1,10,5};cmd(0xb,a,3);usleep(50000);lights("without sound");
 int bpp=(44100/8000+5)*4*2*S;unsigned char q[5]={0,2,bpp&255,bpp>>8,1};cmd(9,q,5);for(int i=0;i<100&&ans<0;i++)usleep(10000);printf("sound settings answer %d\n",ans);
 for(int i=0;i<NT;i++){out[i]=libusb_alloc_transfer(NP);libusb_fill_iso_transfer(out[i],h,6,calloc(512,NP),512*NP,NP,outdone,(void*)(long)i,0);in[i]=libusb_alloc_transfer(NP);libusb_fill_iso_transfer(in[i],h,0x82,calloc(512,NP),512*NP,NP,indone,0,0);libusb_set_iso_packet_lengths(in[i],512);}
 for(int i=0;i<NT;i++){pending++;if(libusb_submit_transfer(in[i])){pending--;puts("cannot start");break;}}pthread_create(&t,0,events,0);
 usleep(1000000);long e1=errs;lights("with sound");usleep((secs-1)*1e6);
 double d=lastAt-firstAt;printf("%.0f frames a second, in %ld, out %ld packets\nerrors %ld (first second %ld): in %ld, out %ld, packet %ld; wrong check bytes %ld, alarms %ld, no buffer %ld\ncontrol packets %d\ninput peaks %d %d %d %d\n",bytesin/16.0/d,pin,pout,errs,e1,e_in,e_out,e_pkt,bad,outpanic,noout,ctl,peak[0],peak[1],peak[2],peak[3]);
 printf("mode %d, tried %ld; submit errors:",mode,tries);for(int i=0;i<16;i++)if(subm[i])printf(" %d:%ld",-i,subm[i]);printf("\ncheck bytes:");for(int i=0;i<256;i++)if(hist[i])printf(" %02x:%ld",i,hist[i]);puts("");
 for(int i=0;i<192;i++)if(led(i,0))break;
 run=0;for(int i=0;i<NT;i++)libusb_cancel_transfer(in[i]);double e=now();while(pending>0&&now()-e<2)usleep(10000);pending=0;quit_=1;pthread_join(t,0);pthread_join(p4,0);pthread_join(p1,0);libusb_set_interface_alt_setting(h,0,0);libusb_release_interface(h,0);libusb_close(h);return 0;}
