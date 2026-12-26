// SPDX-License-Identifier: MIT
// Kodeck v0.5: FT6336U polling, separate analog joystick from IIO ADC1;
// GPIO keys are exposed by gpio-keys-polled. Linux evdev/uinput, no MMU needed.
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <linux/uinput.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <time.h>

struct axis { int center,lo,hi; };
static volatile sig_atomic_t running=1;
static void stop(int s){(void)s;running=0;}
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
static int fixed_calibration=0;
static int axis_value(struct axis *a,int raw,int invert){
    if(!fixed_calibration&&raw<a->lo) a->lo=raw;
    if(!fixed_calibration&&raw>a->hi) a->hi=raw;
    int delta=raw-a->center, span=delta<0?a->center-a->lo:a->hi-a->center;
    if(span<1) return 0;
    int v=clamp(delta*32767/span,-32767,32767);
    int mag=abs(v); if(mag<=4915) return 0;
    int scaled=(mag-4915)*32767/(32767-4915);
    int out=v<0?-scaled:scaled;
    return invert?-out:out; // evdev Y is positive down; X is inverted on PCB.
}
static int touch_map(int rx,int ry,int *x,int *y){
    if(rx<0||rx>=240||ry<0||ry>=320) return -1;
    *x=ry; *y=239-rx; return 0;
}
static int emit(int fd,unsigned short t,unsigned short c,int v){
    struct input_event e={0}; e.type=t; e.code=c; e.value=v;
    return write(fd,&e,sizeof e)==sizeof e?0:-1;
}
static int abs_axis(int fd,unsigned code,int lo,int hi){
    struct uinput_abs_setup a={0}; a.code=code; a.absinfo.minimum=lo;a.absinfo.maximum=hi;
    if(ioctl(fd,UI_SET_ABSBIT,code)<0) return -1;
    return ioctl(fd,UI_ABS_SETUP,&a);
}
static int new_input(int touch){
    int fd=open("/dev/uinput",O_WRONLY|O_CLOEXEC);
    if(fd<0) return -1;
    struct uinput_setup setup={0};
    snprintf(setup.name,sizeof setup.name,"Kodeck %s",touch?"FT6336U touchscreen":"analog stick");
    setup.id.bustype=touch?BUS_I2C:BUS_HOST;
    setup.id.vendor=0x303a;setup.id.product=touch?0x6336:0x0005;setup.id.version=touch?1:2;
    if(ioctl(fd,UI_SET_EVBIT,EV_ABS)<0) goto fail;
    if(touch){
        if(ioctl(fd,UI_SET_EVBIT,EV_KEY)<0||ioctl(fd,UI_SET_KEYBIT,BTN_TOUCH)<0||
           ioctl(fd,UI_SET_PROPBIT,INPUT_PROP_DIRECT)<0||
           abs_axis(fd,ABS_X,0,319)<0||abs_axis(fd,ABS_Y,0,239)<0) goto fail;
    }else{
        if(abs_axis(fd,ABS_X,-32767,32767)<0||abs_axis(fd,ABS_Y,-32767,32767)<0)goto fail;
    }
    if(ioctl(fd,UI_DEV_SETUP,&setup)<0||ioctl(fd,UI_DEV_CREATE)<0)goto fail;
    return fd;
fail: close(fd);return -1;
}
static int read_touch(int fd,int *x,int *y){
    uint8_t reg=2,data[5]={0};
    struct i2c_msg msg[2]={
        {.addr=0x38,.flags=0,.len=1,.buf=&reg},
        {.addr=0x38,.flags=I2C_M_RD,.len=sizeof data,.buf=data},
    };
    struct i2c_rdwr_ioctl_data q={.msgs=msg,.nmsgs=2};
    if(ioctl(fd,I2C_RDWR,&q)!=2)return -1;
    int n=data[0]&15;
    if(n==0)return 0;
    if(n>2)return -1;
    int rx=((data[1]&15)<<8)|data[2],ry=((data[3]&15)<<8)|data[4];
    return touch_map(rx,ry,x,y)<0?-1:1;
}
static int find_touch(void){
    glob_t g={0}; int fd=-1;
    if(glob("/dev/i2c-*",0,NULL,&g)==0){
       for(size_t i=0;i<g.gl_pathc;i++){
           int f=open(g.gl_pathv[i],O_RDWR|O_CLOEXEC),x,y;
           if(f>=0&&read_touch(f,&x,&y)>=0){fd=f;break;}
           if(f>=0)close(f);
       }
    }globfree(&g);return fd;
}
static int read_axis(int fd,int *v){
    char b[24]={0}; if(lseek(fd,0,SEEK_SET)<0)return -1;
    ssize_t n=read(fd,b,sizeof b-1);if(n<1)return -1;
    char *end;long t=strtol(b,&end,10);if(end==b||t<0||t>4095)return -1;
    *v=(int)t;return 0;
}
static int find_adc(int *x,int *y){
    glob_t g={0};if(glob("/sys/bus/iio/devices/iio:device*",0,NULL,&g))return -1;
    int found=-1;
    for(size_t i=0;i<g.gl_pathc;i++){
      char p[256],b[64]={0};snprintf(p,sizeof p,"%s/name",g.gl_pathv[i]);
      int f=open(p,O_RDONLY);ssize_t n=f>=0?read(f,b,sizeof b-1):-1;if(f>=0)close(f);
      if(n<1||strncmp(b,"esp32s3-adc1",12))continue;
      snprintf(p,sizeof p,"%s/in_voltage3_raw",g.gl_pathv[i]);*x=open(p,O_RDONLY|O_CLOEXEC);
      snprintf(p,sizeof p,"%s/in_voltage4_raw",g.gl_pathv[i]);*y=open(p,O_RDONLY|O_CLOEXEC);
      if(*x>=0&&*y>=0){found=0;break;}if(*x>=0)close(*x);if(*y>=0)close(*y);*x=*y=-1;
    }globfree(&g);return found;
}
static int calibrate(int fd,struct axis *a){
    long sum=0;int x;for(int i=0;i<16;i++){if(read_axis(fd,&x)<0)return -1;sum+=x;usleep(2000);}
    a->center=(int)(sum/16);a->lo=clamp(a->center-300,0,4095);a->hi=clamp(a->center+300,0,4095);return 0;
}
static int load_saved(struct axis *x,struct axis *y){
    int fd=open("/home/kodeck/.stick-calibration",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return -1;
    char buf[128]={0};ssize_t n=read(fd,buf,sizeof buf-1);close(fd);
    if(n<=0)return -1;
    struct axis a,b;
    if(sscanf(buf,"%d %d %d %d %d %d",&a.center,&a.lo,&a.hi,&b.center,&b.lo,&b.hi)!=6)return -1;
    if(a.lo<0||b.lo<0||a.hi>4095||b.hi>4095||a.center-a.lo<25||a.hi-a.center<25||b.center-b.lo<25||b.hi-b.center<25)return -1;
    *x=a;*y=b;fixed_calibration=1;return 0;
}
static void release(int fd){if(fd>=0){ioctl(fd,UI_DEV_DESTROY);close(fd);}}
int main(int argc,char **argv){
    if(argc>1&&!strcmp(argv[1],"--selftest")){
       struct axis a={1862,1562,2162};int x,y;
       if(axis_value(&a,1862,1)!=0||axis_value(&a,1000,1)<=0||axis_value(&a,2600,1)>=0||
          touch_map(0,0,&x,&y)||x!=0||y!=239||touch_map(239,319,&x,&y)||x!=319||y!=0||
          touch_map(240,0,&x,&y)!=-1)return 1;
       puts("axis and touch transform tests passed");return 0;
    }
    signal(SIGINT,stop);signal(SIGTERM,stop);
    int i2c=find_touch(),tfd=i2c>=0?new_input(1):-1;
    int ax=-1,ay=-1,jfd=-1;struct axis sx,sy;
    if(!find_adc(&ax,&ay)&&(load_saved(&sx,&sy)==0||(!calibrate(ax,&sx)&&!calibrate(ay,&sy))))jfd=new_input(0);
    if(jfd>=0)fprintf(stderr,"stick centered X=%d Y=%d\n",sx.center,sy.center);
    if(tfd<0)fprintf(stderr,"touch not available\n");
    if(jfd<0)fprintf(stderr,"ADC1 joystick not available\n");
    if(tfd<0&&jfd<0)return 1;
    int held=0,errors=0,adc_errors=0,lastx=0,lasty=0;
    while(running){
      if(tfd>=0){
        int x,y,ret=read_touch(i2c,&x,&y);
        if(ret>0){errors=0;emit(tfd,EV_ABS,ABS_X,x);emit(tfd,EV_ABS,ABS_Y,y);if(!held){emit(tfd,EV_KEY,BTN_TOUCH,1);held=1;}emit(tfd,EV_SYN,SYN_REPORT,0);}
        else if(ret==0||++errors>=3){if(held){emit(tfd,EV_KEY,BTN_TOUCH,0);emit(tfd,EV_SYN,SYN_REPORT,0);held=0;}}
      }
      if(jfd>=0){
        int x,y;
        if(!read_axis(ax,&x)&&!read_axis(ay,&y)){adc_errors=0;x=axis_value(&sx,x,1);y=axis_value(&sy,y,0);if(x!=lastx||y!=lasty){emit(jfd,EV_ABS,ABS_X,x);emit(jfd,EV_ABS,ABS_Y,y);emit(jfd,EV_SYN,SYN_REPORT,0);lastx=x;lasty=y;}}
        else if(++adc_errors>=3){emit(jfd,EV_ABS,ABS_X,0);emit(jfd,EV_ABS,ABS_Y,0);emit(jfd,EV_SYN,SYN_REPORT,0);release(jfd);jfd=-1;fprintf(stderr,"ADC timeout; stick released\n");}
      }
      if(tfd<0&&jfd<0)break;
      usleep(16000);
    }
    release(tfd);release(jfd);if(i2c>=0)close(i2c);if(ax>=0)close(ax);if(ay>=0)close(ay);return 0;
}
