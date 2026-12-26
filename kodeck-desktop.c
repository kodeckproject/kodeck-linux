/* Kodeck Linux UI prototype. SPDX-License-Identifier: MIT */
#include <ctype.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define W 320
#define H 240
#define RGB(r,g,b) ((uint16_t)(((r)&248)<<8|((g)&252)<<3|((b)>>3)))
#define BG RGB(10,18,30)
#define PANEL RGB(20,33,49)
#define BORDER RGB(42,65,84)
#define FG RGB(232,244,249)
#define DIM RGB(133,163,180)
#define ACC RGB(53,214,207)
#define GREEN RGB(93,220,137)
#define ORANGE RGB(255,168,77)
#define RED RGB(238,91,101)

static uint16_t fb[W*H], original[W*H];
static volatile sig_atomic_t running=1;
static int page=0, focus=0, sx=0, sy=0, tx=160, ty=120, touch=0, touched=0, down[6], sound_status=0;
static int battery=-1, usb=-1, percent=-1, memtotal=0, memavail=0, inputcount=0;
static char ip[INET_ADDRSTRLEN]="OFFLINE";
static int menu_open=0, menu_focus=0, file_focus=0, file_scroll=0, file_count=0, file_error=0, preview_scroll=0;
struct file_item {char name[100]; int dir; long bytes;};
static struct file_item files[48];
static char file_path[256]="/home/kodeck", preview_name[100], preview_text[20][49];
static int preview_count=0, preview_binary=0, preview_more=0;
static void file_list(void);
static void open_file_item(void);
static void file_parent(void);
static void open_icon(int icon);
static void menu_select(int i);
struct stickcal {int cx,lx,hx,cy,ly,hy;};
static struct stickcal calib, trial;
static int cal_valid=0, cal_stage=0, cal_samples=0, cal_result=0, rawx=-1,rawy=-1, old_driver=1;
static long cal_start=0, cal_sumx=0,cal_sumy=0;
static char adcpath[224];
static const char *calfile="/home/kodeck/.stick-calibration";
static long nowms(void);
static void begin_cal(void);
static void finish_cal(void);
static void step(int dx,int dy);
static int stick_poll(void);
static const unsigned char glyph[37][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
 {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,14},{17,17,17,31,17,17,17},
 {14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
 {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
 {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
 {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14},{14,17,17,15,1,1,14},{0,0,0,0,0,0,0}};
static unsigned rows(char c,int r){
 if(c>='a'&&c<='z')c-=32;
 if(c>='A'&&c<='Z')return glyph[c-'A'][r];
 if(c>='0'&&c<='9')return glyph[26+c-'0'][r];
 if(c=='-')return r==3?31:0;
 if(c=='.')return r==6?4:0;
 if(c==':')return (r==2||r==5)?4:0;
 if(c=='/')return 1u<<(r*5/7);
 if(c=='%'){static const unsigned char g[]={17,2,4,8,17,0,0};return g[r];}
 if(c=='+')return r==3?14:(r==2||r==4)?4:0;
 if(c=='<')return r==3?16:(r==2||r==4)?8:(r==1||r==5)?4:0;
 if(c=='?')return r==0?14:r==1?17:r==2?2:r==3?4:r==5?4:0;
 return 0;
}
static void rect(int x,int y,int w,int h,uint16_t c){
 if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;}
 if(x>=W||y>=H||w<=0||h<=0)return;
 if(w>W-x)w=W-x;
 if(h>H-y)h=H-y;
 for(int yy=y;yy<y+h;yy++)for(int xx=x;xx<x+w;xx++)fb[yy*W+xx]=c;
}
static void box(int x,int y,int w,int h,uint16_t c){rect(x,y,w,1,c);rect(x,y+h-1,w,1,c);rect(x,y,1,h,c);rect(x+w-1,y,1,h,c);}
static void rounded(int x,int y,int w,int h,uint16_t c){rect(x+3,y,w-6,h,c);rect(x,y+3,w,h-6,c);rect(x+1,y+1,w-2,h-2,c);}
static void text(int x,int y,const char*s,int scale,uint16_t c){
 for(;*s;s++,x+=6*scale){
  if(x>=W)break;
  for(int r=0;r<7;r++){unsigned bits=rows(*s,r);for(int col=0;col<5;col++)if(bits&(16u>>col))rect(x+col*scale,y+r*scale,scale,scale,c);}
 }
}
static void bar(int x,int y,int w,int h,int value,uint16_t color){
 rounded(x,y,w,h,BORDER);if(value<0)return;if(value>100)value=100;
 int n=(w-4)*value/100;if(n>0)rect(x+2,y+2,n,h-4,color);
}
static void circle(int x,int y,int radius,uint16_t c){
 for(int yy=-radius;yy<=radius;yy++)for(int xx=-radius;xx<=radius;xx++)
 if(xx*xx+yy*yy<=radius*radius)rect(x+xx,y+yy,1,1,c);
}
static void ring(int x,int y,int r,uint16_t c){
 for(int yy=-r;yy<=r;yy++)for(int xx=-r;xx<=r;xx++){int d=xx*xx+yy*yy;if(d<=r*r&&d>=(r-1)*(r-1))rect(x+xx,y+yy,1,1,c);}
}
static const char*names[]={"KODECK DESKTOP","SYSTEM","CONTROLS","WI-FI","AUDIO","CALIBRATE","FILES","VIEWER","APPS"};
static const int icon_pages[]={6,1,3,2,4,8};
static const char *icon_labels[]={"FILES","SYSTEM","WI-FI","CONTROLS","AUDIO","APPS"};
static const char *menu_labels[]={"FILES","SYSTEM","WI-FI","CONTROLS","AUDIO","APPS","EXIT TO CONSOLE"};

static int clamp(int a,int lo,int hi){return a<lo?lo:a>hi?hi:a;}
static void header(void){
 rect(0,0,W,36,PANEL);rect(0,35,W,1,BORDER);
 text(10,9,page?"<":"K",2,ACC);text(29,9,names[page],2,FG);
 char b[24];if(percent>=0)snprintf(b,sizeof b,"%d%%",percent);else strcpy(b,"--%");
 text(253,10,b,1,DIM);box(285,8,23,12,DIM);rect(308,11,3,6,DIM);
 int fill=percent<0?0:clamp(percent,0,100)*19/100;rect(287,10,fill,8,percent<15?ORANGE:GREEN);
}
static void footer(const char*s){rect(0,214,W,26,PANEL);text(10,224,s,1,DIM);}
static void icon(int i){
 int x=12+(i%3)*101,y=13+(i/3)*95,cx=x+47;
 if(focus==i&&!menu_open){rounded(x,y,94,83,RGB(34,63,89));box(x+1,y+1,92,81,ACC);}
 if(i==0){rounded(cx-23,y+17,46,32,RGB(232,180,69));rect(cx-21,y+12,21,10,RGB(242,200,95));rect(cx-22,y+23,44,25,RGB(255,215,115));}
 if(i==1){rounded(cx-22,y+11,44,34,RGB(115,152,188));rect(cx-18,y+15,36,23,RGB(21,46,58));rect(cx-4,y+45,8,7,DIM);rect(cx-14,y+52,28,3,FG);text(cx-12,y+23,"SYS",1,GREEN);}
 if(i==2){for(int r=10;r<=27;r+=8)for(int xx=-r;xx<=r;xx++)for(int yy=-r;yy<0;yy++){int d=xx*xx+yy*yy;if(d<=r*r&&d>=(r-3)*(r-3))rect(cx+xx,y+45+yy,1,1,ACC);}circle(cx,y+46,3,GREEN);}
 if(i==3){rounded(cx-24,y+17,48,30,RGB(122,145,166));rect(cx-17,y+27,15,5,FG);rect(cx-12,y+22,5,15,FG);circle(cx+10,y+28,4,ORANGE);circle(cx+17,y+35,4,ACC);}
 if(i==4){rect(cx-18,y+25,14,16,FG);for(int k=0;k<16;k++)rect(cx-4,y+25-k/2,1+k,16+k,RGB(158,183,199));for(int r=15;r<=24;r+=8)for(int xx=0;xx<=r;xx++)for(int yy=-r;yy<=r;yy++){int d=xx*xx+yy*yy;if(d<=r*r&&d>=(r-2)*(r-2))rect(cx+xx,y+33+yy,1,1,ACC);}}
 if(i==5){rounded(cx-22,y+11,44,37,RGB(153,170,184));rect(cx-18,y+15,36,29,RGB(19,31,37));text(cx-13,y+24,">",2,GREEN);rect(cx+2,y+36,9,2,FG);}
 int len=(int)strlen(icon_labels[i]);int scale=len<=6?2:1;
 text(cx-len*3*scale,y+62,icon_labels[i],scale,FG);
}
static void desktop_bar(void){
 rect(0,211,W,29,RGB(39,51,66));rect(0,211,W,1,RGB(132,157,184));
 rounded(4,215,67,22,menu_open?RGB(60,106,124):RGB(68,86,109));
 box(5,216,65,20,RGB(114,144,167));text(12,222,"MENU",1,FG);
 text(83,222,"KODECK LINUX",1,DIM);
 char a[28];snprintf(a,sizeof a,"%s %d%%",strcmp(ip,"OFFLINE")?"WIFI":"OFF",percent<0?0:percent);
 text(233,222,a,1,percent>=15?GREEN:ORANGE);
}
static void desktop(void){
 for(int y=0;y<211;y++){unsigned shade=(unsigned)y;rect(0,y,W,1,RGB(14+shade/10,31+shade/7,53+shade/5));}
 for(int x=0;x<W;x++){int z=x<120?180-x/4:150+(x-120)/5;rect(x,z,1,211-z,RGB(28,66,79));int z2=x<189?198-(x/9):177+(x-189)/5;rect(x,z2,1,211-z2,RGB(26,53,64));}
 for(int i=0;i<6;i++)icon(i);
 desktop_bar();
 if(menu_open){
  rounded(5,55,176,154,RGB(28,42,58));box(5,55,176,154,ACC);
  text(14,61,"APPLICATIONS",1,ACC);rect(13,73,158,1,BORDER);
  for(int i=0;i<7;i++){int y=78+i*17;if(i==menu_focus)rect(10,y-2,166,16,RGB(53,91,103));text(17,y+2,menu_labels[i],1,i==menu_focus?FG:DIM);}
 }
}
static int compare_file(const void *pa,const void *pb){
 const struct file_item*a=pa,*b=pb;
 if(a->dir!=b->dir)return b->dir-a->dir;
 return strcasecmp(a->name,b->name);
}
static void file_list(void){
 file_count=0;file_focus=file_scroll=0;file_error=0;DIR*d=opendir(file_path);
 if(!d){file_error=1;return;}
 struct dirent*e;
 while((e=readdir(d))&&file_count<(int)(sizeof files/sizeof files[0])){
  if(e->d_name[0]=='.'||strlen(e->d_name)>=sizeof files[0].name)continue;
  char p[512];if(snprintf(p,sizeof p,"%s/%s",file_path,e->d_name)>=(int)sizeof p)continue;
  struct stat st;if(lstat(p,&st)||(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)))continue;
  struct file_item *f=&files[file_count++];strcpy(f->name,e->d_name);f->dir=S_ISDIR(st.st_mode);f->bytes=(long)st.st_size;
 }
 closedir(d);qsort(files,file_count,sizeof files[0],compare_file);
}
static void file_parent(void){
 if(!strcmp(file_path,"/home/kodeck")){page=0;return;}
 char*s=strrchr(file_path,'/');if(s&&s>file_path)*s=0;
 if(strncmp(file_path,"/home/kodeck",12))strcpy(file_path,"/home/kodeck");
 file_list();
}
static void file_move(int d){
 if(!file_count)return;
 file_focus=clamp(file_focus+d,0,file_count-1);
 if(file_focus<file_scroll)file_scroll=file_focus;
 if(file_focus>=file_scroll+6)file_scroll=file_focus-5;
}
static void open_file_item(void){
 if(file_focus<0||file_focus>=file_count)return;
 struct file_item*f=&files[file_focus];
 char p[512];if(snprintf(p,sizeof p,"%s/%s",file_path,f->name)>=(int)sizeof p)return;
 if(f->dir){if(strlen(p)>=sizeof file_path)return;strcpy(file_path,p);file_list();return;}
 int fd=open(p,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
 preview_count=0;preview_scroll=0;preview_binary=0;preview_more=0;snprintf(preview_name,sizeof preview_name,"%s",f->name);
 if(fd<0){strcpy(preview_text[preview_count++],"CANNOT OPEN FILE");page=7;return;}
 unsigned char sample[1000];ssize_t n=read(fd,sample,sizeof sample);close(fd);
 if(n<0){strcpy(preview_text[preview_count++],"READ ERROR");page=7;return;}
 int col=0;
 for(ssize_t i=0;i<n&&preview_count<20;i++){
  unsigned char c=sample[i];
  if(c==0){preview_binary=1;break;}
  if(c=='\r')continue;
  if(c=='\n'||col==48){preview_text[preview_count][col]=0;preview_count++;col=0;if(c=='\n')continue;if(preview_count>=20){preview_more=1;break;}}
  preview_text[preview_count][col++]=(c>=32&&c<127)?(char)c:'.';
 }
 if(col&&preview_count<20){preview_text[preview_count][col]=0;preview_count++;}
 if(n==sizeof sample)preview_more=1;
 if(preview_binary){preview_count=1;snprintf(preview_text[0],sizeof preview_text[0],"BINARY FILE / %ld BYTES",f->bytes);}
 if(!preview_count){strcpy(preview_text[0],"EMPTY FILE");preview_count=1;}
 page=7;
}
static void open_icon(int i){if(i<0||i>5)return;menu_open=0;page=icon_pages[i];if(page==6)file_list();}
static void menu_select(int i){if(i==6){running=0;return;}open_icon(i);}
static void label(int x,int y,const char*l,const char*v){text(x,y,l,1,DIM);text(x,y+11,v,2,FG);}
static void render(void){
 rect(0,0,W,H,BG);if(page)header();
 char b[64];
 if(page==0){
  desktop();
 }else if(page==1){
  label(14,46,"KERNEL","LINUX 7.2.4");label(174,46,"DISPLAY","320 X 240");
  snprintf(b,sizeof b,"%d / %d KB",memtotal-memavail,memtotal);label(14,88,"MEMORY USED",b);
  bar(14,116,292,10,memtotal?100*(memtotal-memavail)/memtotal:0,ACC);
  if(battery>=0)snprintf(b,sizeof b,"%d MV",battery);else strcpy(b,"UNKNOWN");
  label(14,143,"BATTERY",b);if(usb>=0)snprintf(b,sizeof b,"%d MV",usb);else strcpy(b,"UNKNOWN");
  label(174,143,"USB",b);bar(14,181,292,12,percent,GREEN);
  footer("B OR TOP LEFT TO RETURN");
 }else if(page==2){
  text(12,44,"ANALOG STICK",1,DIM);ring(77,114,49,BORDER);rect(28,114,98,1,BORDER);rect(77,65,1,98,BORDER);
  circle(77+sx*43/32767,114+sy*43/32767,7,ACC);
  snprintf(b,sizeof b,"X %d  Y %d",sx,sy);text(12,171,b,1,FG);
  text(168,44,"GPIO BUTTONS",1,DIM);
  const char*keys[]={"A","B","X","Y","L","R"};
  for(int i=0;i<6;i++){int x=168+(i%3)*45,y=62+(i/3)*40;rounded(x,y,39,34,down[i]?GREEN:PANEL);box(x,y,39,34,BORDER);text(x+15,y+10,keys[i],2,down[i]?BG:FG);}
  snprintf(b,sizeof b,"TOUCH %d / %d",tx,ty);text(168,150,b,1,DIM);
  text(168,164,touch?"TOUCH ACTIVE":"NO CONTACT",1,touch?GREEN:DIM);
  if(touched||touch){ring(tx,ty,8,ORANGE);circle(tx,ty,2,ORANGE);}
  rounded(168,185,140,24,PANEL);box(168,185,140,24,ACC);
  text(177,193,cal_result<0?"RETRY CALIBRATION":cal_result>0?"CAL SAVED / RETRY":"CALIBRATE STICK",1,ACC);
  footer("TAP CALIBRATE OR HOLD X / B BACK");
 }else if(page==3){
  rounded(12,46,296,88,PANEL);text(23,56,"ESPSTA0",1,DIM);
  text(23,73,strcmp(ip,"OFFLINE")? "CONNECTED":"NOT CONNECTED",2,strcmp(ip,"OFFLINE")?GREEN:ORANGE);
  text(23,101,ip,2,FG);
  text(14,148,"CONNECT FROM USB CONSOLE",1,DIM);
  text(14,165,"WIFI SCAN / WIFI / WIFI STATUS",1,FG);
  footer("B OR TOP LEFT TO RETURN");
 }else if(page==4){
  text(14,48,"MAX98357A / PCM",2,FG);text(14,78,"16 KHZ  16 BIT  MONO",1,DIM);
  rounded(34,103,252,58,PANEL);box(34,103,252,58,ACC);text(67,124,"PLAY TEST TONE",2,ACC);
  text(14,181,sound_status>0?"PLAYBACK OK":sound_status<0?"AUDIO ERROR":"PRESS A OR TAP",1,sound_status<0?RED:DIM);
  footer("B OR TOP LEFT TO RETURN");
 }else if(page==5){
  text(14,48,cal_stage==1?"RELEASE STICK":"MOVE FULL RANGE",2,FG);
  text(14,77,cal_stage==1?"DO NOT TOUCH FOR 2 SECONDS":"ROTATE TO ALL FOUR EXTREMES",1,DIM);
  snprintf(b,sizeof b,"RAW X %d  Y %d",rawx,rawy);text(14,101,b,2,ACC);
  if(cal_stage==2){
    snprintf(b,sizeof b,"X %d / %d / %d",trial.lx,trial.cx,trial.hx);text(14,131,b,1,FG);
    snprintf(b,sizeof b,"Y %d / %d / %d",trial.ly,trial.cy,trial.hy);text(14,145,b,1,FG);
  }
  long secs=nowms()-cal_start;int progress=clamp((int)(secs/(cal_stage==1?20:100)),0,100);
  bar(14,174,292,13,progress,ACC);
  text(14,193,cal_stage==1?"CENTERING...":"PRESS A TO SAVE OR WAIT",1,DIM);
  footer("B CANCEL");
 }else if(page==6){
  rounded(8,41,304,22,PANEL);text(12,49,"UP",1,ACC);text(35,49,file_path,1,DIM);
  for(int i=0;i<6;i++){int j=file_scroll+i,y=68+i*22;if(j>=file_count)break;
    rect(9,y,302,20,j==file_focus?RGB(40,71,86):PANEL);
    text(14,y+6,files[j].dir?"DIR":"FILE",1,files[j].dir?ORANGE:DIM);
    char n[37];snprintf(n,sizeof n,"%.36s",files[j].name);text(47,y+6,n,1,FG);
  }
  if(file_error)text(14,83,"CANNOT READ DIRECTORY",1,ORANGE);
  else if(!file_count)text(14,83,"EMPTY DIRECTORY",1,DIM);
  footer("A OPEN  B UP  STICK MOVE");
 }else if(page==7){
  text(12,43,preview_name,1,ACC);
  for(int i=0;i<10;i++){int n=preview_scroll+i;if(n>=preview_count)break;text(12,60+i*14,preview_text[n],1,FG);}
  if(preview_more)text(12,202,"PREVIEW LIMITED",1,DIM);
  footer("UP / DOWN SCROLL  B FILES");
 }else if(page==8){
  text(12,45,"CONSOLE APPLICATIONS",2,FG);
  text(12,81,"FROM USB SERIAL 115200:",1,DIM);
  text(12,102,"TERM=XTERM ~/HTOP",1,ACC);
  text(12,123,"KODECK-FETCH",1,ACC);
  text(12,144,"~/KODECK-UI",1,ACC);
  text(12,181,"B RETURN TO DESKTOP",1,DIM);
  footer("MENU / EXIT RETURNS TO SHELL");
 }
}
static long nowms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (long)t.tv_sec*1000+t.tv_nsec/1000000;}
static int readnum(const char*p){FILE*f=fopen(p,"r");int v=-1;if(f){if(fscanf(f,"%d",&v)!=1)v=-1;fclose(f);}return v;}
static int adc(unsigned ch){
 glob_t g={0};int v=-1;if(glob("/sys/bus/iio/devices/iio:device*",0,NULL,&g)==0){
 for(size_t i=0;i<g.gl_pathc;i++){char p[256],name[64]={0};snprintf(p,sizeof p,"%s/name",g.gl_pathv[i]);FILE*f=fopen(p,"r");if(!f)continue;fgets(name,sizeof name,f);fclose(f);if(strncmp(name,"esp32s3-adc1",12))continue;
 snprintf(p,sizeof p,"%s/in_voltage%u_input",g.gl_pathv[i],ch);int a=readnum(p);if(a>=0&&a<5000)v=a*2;break;}
 }globfree(&g);return v;
}
static int validcal(const struct stickcal*c){
 return c->lx>=0&&c->hx<=4095&&c->ly>=0&&c->hy<=4095&&
 c->cx-c->lx>=25&&c->hx-c->cx>=25&&c->cy-c->ly>=25&&c->hy-c->cy>=25;
}
static void load_cal(void){
 FILE*f=fopen(calfile,"r");if(!f)return;
 struct stickcal c;if(fscanf(f,"%d %d %d %d %d %d",&c.cx,&c.lx,&c.hx,&c.cy,&c.ly,&c.hy)==6&&validcal(&c)){calib=c;cal_valid=1;cal_result=1;}fclose(f);
}
static int save_cal(const struct stickcal*c){
 char tmp[]="/home/kodeck/.stick-calibration.XXXXXX";int fd=mkstemp(tmp);if(fd<0)return -1;
 FILE*f=fdopen(fd,"w");if(!f){close(fd);unlink(tmp);return -1;}
 int ok=fprintf(f,"%d %d %d %d %d %d\n",c->cx,c->lx,c->hx,c->cy,c->ly,c->hy)>0;
 if(fclose(f)!=0)ok=0;
 if(!ok||rename(tmp,calfile)){unlink(tmp);return -1;}return 0;
}
static int raw_axis(unsigned ch){
 if(!adcpath[0]){glob_t g={0};if(glob("/sys/bus/iio/devices/iio:device*",0,NULL,&g)==0){
 for(size_t i=0;i<g.gl_pathc;i++){char p[256],name[64]={0};snprintf(p,sizeof p,"%s/name",g.gl_pathv[i]);FILE*f=fopen(p,"r");if(!f)continue;fgets(name,sizeof name,f);fclose(f);
 if(!strncmp(name,"esp32s3-adc1",12)&&strlen(g.gl_pathv[i])<sizeof adcpath){strcpy(adcpath,g.gl_pathv[i]);break;}
 } }globfree(&g);}
 if(!adcpath[0])return -1;
 char p[256];snprintf(p,sizeof p,"%s/in_voltage%u_raw",adcpath,ch);
 int v=readnum(p);return v>=0&&v<=4095?v:-1;
}
static int calibrated_axis(int raw,int center,int lo,int hi,int inv){
 int d=raw-center, span=d<0?center-lo:hi-center;
 if(span<25)return 0;
 int v=clamp(d*32767/span,-32767,32767), mag=abs(v);
 if(mag<=3276)return 0;
 int out=(mag-3276)*32767/(32767-3276);
 if(v<0)out=-out;
 return inv?-out:out;
}
static void begin_cal(void){
 page=5;cal_stage=1;cal_result=0;cal_start=nowms();cal_samples=0;cal_sumx=cal_sumy=0;rawx=rawy=-1;
}
static void finish_cal(void){
 if(cal_stage==2&&validcal(&trial)&&save_cal(&trial)==0){calib=trial;cal_valid=1;cal_result=1;}
 else cal_result=-1;
 cal_stage=0;page=2;
}
static int stick_poll(void){
 if(!cal_valid&&page!=5)return 0;
 int a=raw_axis(3),b=raw_axis(4);
 if(a<0||b<0){if(page==5&&nowms()-cal_start>3000)finish_cal();return 0;}
 rawx=a;rawy=b;
 if(page==5){
  if(cal_stage==1){
   cal_sumx+=a;cal_sumy+=b;cal_samples++;
   if(nowms()-cal_start>=2000&&cal_samples>=8){
    trial.cx=(int)(cal_sumx/cal_samples);trial.cy=(int)(cal_sumy/cal_samples);
    trial.lx=trial.hx=trial.cx;trial.ly=trial.hy=trial.cy;cal_stage=2;cal_start=nowms();
   }
  }else if(cal_stage==2){
   if(a<trial.lx)trial.lx=a;
   if(a>trial.hx)trial.hx=a;
   if(b<trial.ly)trial.ly=b;
   if(b>trial.hy)trial.hy=b;
   if(nowms()-cal_start>=10000)finish_cal();
  }
  return 1;
 }
 sx=calibrated_axis(a,calib.cx,calib.lx,calib.hx,1);
 sy=calibrated_axis(b,calib.cy,calib.ly,calib.hy,0);
 return 1;
}
static int estimate(int mv){int x[]={3200,3400,3550,3650,3730,3800,3870,3950,4050,4200},y[]={0,2,5,10,20,40,60,80,95,100};if(mv<0)return -1;if(mv<=x[0])return 0;for(int i=1;i<10;i++)if(mv<=x[i])return y[i-1]+(mv-x[i-1])*(y[i]-y[i-1])/(x[i]-x[i-1]);return 100;}
static void refresh(void){
 FILE*f=fopen("/proc/meminfo","r");char l[160];if(f){while(fgets(l,sizeof l,f)){if(sscanf(l,"MemTotal: %d",&memtotal)==1)continue;if(sscanf(l,"MemAvailable: %d",&memavail)==1)break;}fclose(f);}
 battery=adc(0);usb=adc(1);percent=estimate(battery);
 int fd=socket(AF_INET,SOCK_DGRAM,0);strcpy(ip,"OFFLINE");if(fd>=0){struct ifreq ifr={0};memcpy(ifr.ifr_name,"espsta0",8);if(ioctl(fd,SIOCGIFADDR,&ifr)==0)inet_ntop(AF_INET,&((struct sockaddr_in*)&ifr.ifr_addr)->sin_addr,ip,sizeof ip);close(fd);}
}
static int complete_write(int fd,const void*buf,size_t n){const unsigned char*p=buf;while(n){ssize_t a=write(fd,p,n);if(a<0&&errno==EINTR)continue;if(a<=0)return -1;p+=a;n-=a;}return 0;}
static int show(int fd,const struct fb_fix_screeninfo *fix){
 if(lseek(fd,0,SEEK_SET)<0)return -1;
 if(fix->line_length==W*2)return complete_write(fd,fb,sizeof fb);
 for(int y=0;y<H;y++){if(lseek(fd,(off_t)y*fix->line_length,SEEK_SET)<0||complete_write(fd,fb+y*W,W*2))return -1;}return 0;
}
static int tone(void){
 int fd=open("/dev/kodeck-audio",O_WRONLY|O_CLOEXEC);if(fd<0)return -1;
 int16_t block[256];unsigned phase=0;int left=16000;
 while(left>0){int count=left>256?256:left;for(int i=0;i<count;i++){phase=(phase+440)%16000;int t=phase<8000?(int)phase:16000-(int)phase;block[i]=(int16_t)((t-4000)*800/4000);}
 if(complete_write(fd,block,count*sizeof *block)){close(fd);return -1;}left-=count;}
 return close(fd);
}
static int keyindex(unsigned c){const unsigned a[]={304,305,307,308,310,311};for(int i=0;i<6;i++)if(c==a[i])return i;return -1;}
static void select_at(int x,int y){
 if(page==0){
   if(y>=211&&x<80){menu_open=!menu_open;menu_focus=0;return;}
   if(menu_open){if(x>=5&&x<181&&y>=78&&y<197){menu_focus=clamp((y-78)/17,0,6);menu_select(menu_focus);}else menu_open=0;return;}
   if(y<211){int col=clamp((x-12)/101,0,2),row=clamp((y-13)/95,0,1);focus=row*3+col;open_icon(focus);return;}
 }else{
   if(x<50&&y<36){if(page==7)page=6;else if(page==6)file_parent();else page=0;cal_stage=0;return;}
   if(page==2&&x>=168&&y>=185&&y<210){begin_cal();return;}
   if(page==4&&x>=34&&x<286&&y>=103&&y<161)sound_status=tone()==0?1:-1;
   if(page==6){if(y>=41&&y<64&&x<50){file_parent();return;}if(y>=68&&y<200){int i=file_scroll+(y-68)/22;if(i<file_count){if(i==file_focus)open_file_item();else file_focus=i;}}}
   if(page==7&&y>195)page=6;
 }
}
static void step(int dx,int dy){
 if(page==0){
  if(menu_open){menu_focus=clamp(menu_focus+dy,0,6);return;}
  int x=focus%3,y=focus/3;focus=clamp(x+dx,0,2)+3*clamp(y+dy,0,1);
 }else if(page==6)file_move(dy?dy:dx*6);
 else if(page==7)preview_scroll=clamp(preview_scroll+dy,0,preview_count>10?preview_count-10:0);
}
static void stop(int unused){(void)unused;running=0;}
static int preview(const char*path,int screen){
 page=screen;focus=1;memtotal=7820;memavail=3272;battery=4100;usb=4850;percent=95;sx=12000;sy=-10000;tx=116;ty=152;touch=1;touched=1;down[0]=1;strcpy(ip,"192.168.1.20");render();
 FILE*f=fopen(path,"wb");if(!f)return 1;fprintf(f,"P6\n%d %d\n255\n",W,H);for(int i=0;i<W*H;i++){unsigned v=fb[i];unsigned char rgb[]={((v>>11)&31)*255/31,((v>>5)&63)*255/63,(v&31)*255/31};fwrite(rgb,1,3,f);}return fclose(f)!=0;
}
int main(int argc,char**argv){
 if(argc>=3&&!strcmp(argv[1],"--preview"))return preview(argv[2],argc>3?clamp(atoi(argv[3]),0,8):0);
 if(argc==2&&!strcmp(argv[1],"--selftest")){if(estimate(3800)!=40||estimate(4300)!=100||estimate(-1)!=-1)return 1;for(int p=0;p<=8;p++){page=p;tx=-10;ty=260;render();}page=0;focus=0;step(1,1);if(focus!=4||calibrated_axis(1000,1500,1000,2500,1)!=32767||calibrated_axis(2500,1500,1000,2500,0)!=32767)return 1;puts("UI tests passed");return 0;}
 signal(SIGINT,stop);signal(SIGTERM,stop);int fd=open("/dev/fb0",O_RDWR|O_CLOEXEC);if(fd<0){perror("fb0");return 1;}
 struct fb_fix_screeninfo fix;struct fb_var_screeninfo var;
 if(ioctl(fd,FBIOGET_FSCREENINFO,&fix)||ioctl(fd,FBIOGET_VSCREENINFO,&var)||var.xres!=W||var.yres!=H||var.bits_per_pixel!=16||var.red.offset!=11||var.green.offset!=5||var.blue.offset!=0||fix.line_length<W*2){fprintf(stderr,"Unsupported framebuffer geometry/format\n");close(fd);return 1;}
 int saved=fix.line_length==W*2&&read(fd,original,sizeof original)==sizeof original;
 struct pollfd pf[3];const char*devs[]={"/dev/input/event0","/dev/input/event1","/dev/input/event2"};
 for(int i=0;i<3;i++){pf[i].fd=open(devs[i],O_RDONLY|O_NONBLOCK|O_CLOEXEC);pf[i].events=POLLIN;if(pf[i].fd>=0)inputcount++;}
 if(!inputcount){fprintf(stderr,"No available input devices\n");close(fd);return 1;}
 struct input_id iid={0};if(pf[2].fd>=0&&!ioctl(pf[2].fd,EVIOCGID,&iid)&&iid.version>=2)old_driver=0;
 load_cal();
 int latch=0,dirty=1;long last=0,bstart=0,xstart=0,shown=0,rawtime=0;
 refresh();render();if(show(fd,&fix)){perror("framebuffer write");running=0;}last=nowms();
 while(running){
  int result=poll(pf,3,80);if(result<0&&errno!=EINTR)break;
  for(int i=0;i<3;i++)if(pf[i].fd>=0&&(pf[i].revents&POLLIN)){
   struct input_event ev;
   while(read(pf[i].fd,&ev,sizeof ev)==sizeof ev){
    if(i==0&&ev.type==EV_KEY){
     int k=keyindex(ev.code);if(k<0)continue;
     int was=down[k];down[k]=ev.value!=0;dirty=1;
     if(!was&&down[k]){
      if(k==0&&page==5&&cal_stage==2&&nowms()-cal_start>1500)finish_cal();
      else if(k==0&&page==0){if(menu_open)menu_select(menu_focus);else open_icon(focus);}
      else if(k==0&&page==6)open_file_item();
      else if(k==0&&page==7)page=6;
      else if(k==2&&page==0){menu_open=!menu_open;menu_focus=0;}
      else if(k==0&&page==4)sound_status=tone()==0?1:-1;
      else if(k==1&&page==5){page=2;cal_stage=0;cal_result=-1;}
      else if(k==1&&page!=2){if(page==0){if(menu_open)menu_open=0;else running=0;}else if(page==7)page=6;else if(page==6)file_parent();else page=0;}
      else if(k==2&&page==2)xstart=nowms();
      else if(k==1&&page==2)bstart=nowms();
     }
     if(k==1&&!down[k])bstart=0;
     if(k==2&&!down[k])xstart=0;
    }else if(i==1){
     if(ev.type==EV_ABS&&ev.code==ABS_X)tx=clamp(ev.value,0,W-1);
     if(ev.type==EV_ABS&&ev.code==ABS_Y)ty=clamp(ev.value,0,H-1);
     if(ev.type==EV_KEY&&ev.code==BTN_TOUCH){
      int old=touch;touch=ev.value!=0;if(touch)touched=1;
      if(old&&!touch){select_at(tx,ty);dirty=1;}
     }
     if(page==2)dirty=1;
    }else if(i==2){
     if(!cal_valid&&ev.type==EV_ABS&&ev.code==ABS_X)sx=clamp(ev.value,-32767,32767);
     if(!cal_valid&&ev.type==EV_ABS&&ev.code==ABS_Y)sy=clamp(old_driver?-ev.value:ev.value,-32767,32767);
     if(ev.type==EV_SYN&&ev.code==SYN_REPORT){
      if(page==2)dirty=1;
      if(abs(sx)<8000&&abs(sy)<8000)latch=0;
      if(!cal_valid&&(page==0||page==6||page==7)&&!latch&&(abs(sx)>18000||abs(sy)>18000)){if(abs(sx)>abs(sy))step(sx>0?1:-1,0);else step(0,sy>0?1:-1);latch=1;dirty=1;}
     }
    }
   }
  }
  long t=nowms();
  if(page==2&&bstart&&t-bstart>900){page=0;bstart=0;dirty=1;}
  if(page==2&&xstart&&t-xstart>900){begin_cal();xstart=0;dirty=1;}
  if((cal_valid||page==5)&&t-rawtime>=100){
   rawtime=t;
   if(stick_poll()){
    if(page==2||page==5)dirty=1;
    if(abs(sx)<8000&&abs(sy)<8000)latch=0;
    if((page==0||page==6||page==7)&&!latch&&(abs(sx)>18000||abs(sy)>18000)){
     if(abs(sx)>abs(sy))step(sx>0?1:-1,0);else step(0,sy>0?1:-1);
     latch=1;dirty=1;
    }
   }
  }
  if(t-last>2500){refresh();last=t;dirty=1;}
  if(dirty&&t-shown>=100){render();if(show(fd,&fix)){perror("framebuffer write");break;}dirty=0;shown=t;}
 }
 if(saved){memcpy(fb,original,sizeof fb);show(fd,&fix);}else{rect(0,0,W,H,BG);show(fd,&fix);}
 for(int i=0;i<3;i++)if(pf[i].fd>=0)close(pf[i].fd);
 close(fd);return 0;
}

