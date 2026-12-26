/* Kodeck PCM playback diagnostic, 16 kHz, mono signed 16-bit little endian. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static int write_all(int fd,const void *data,size_t len) {
 const uint8_t *p=data;
 while(len) {
  ssize_t n=write(fd,p,len);
  if(n<0 && errno==EINTR) continue;
  if(n<=0) return -1;
  p+=n;len-=(size_t)n;
 }
 return 0;
}
static int16_t tone(unsigned n) {
 /* 440 Hz triangle, 1 second, small amplitude with short attack/release. */
 int phase=(int)((n*440u)%16000u);
 int val=phase<8000?phase-4000:12000-phase;
 unsigned env=n<320?n:16000-n<320?16000-n:320;
 return (int16_t)(val*(int)env/640);
}
static int play_tone(int fd) {
 uint8_t b[512];
 for(unsigned n=0;n<16000;) {
  unsigned i=0;
  while(i<sizeof(b) && n<16000) {uint16_t v=(uint16_t)tone(n++);b[i++]=v&255;b[i++]=v>>8;}
  if(write_all(fd,b,i)) return -1;
 }
 return 0;
}
int main(int argc,char **argv) {
 if(argc==2 && !strcmp(argv[1],"--selftest")){
  if(tone(0)!=0 || tone(16000)!=0) return 1;
  for(unsigned i=0;i<16000;i++){int v=tone(i);if(v < -2000 || v > 2000)return 1;}
  puts("PASS: bounded PCM diagnostic tone");return 0;
 }
 if(argc!=2){fprintf(stderr,"Usage: kodeck-play --tone | raw-16k-mono-s16le.pcm | -\n");return 2;}
 FILE *in=NULL;
 int istone=!strcmp(argv[1],"--tone");
 if(!istone){in=!strcmp(argv[1],"-")?stdin:fopen(argv[1],"rb");if(!in){perror("input");return 1;}}
 int fd=open("/dev/kodeck-audio",O_WRONLY);
 if(fd<0){perror("/dev/kodeck-audio");if(in&&in!=stdin)fclose(in);return 1;}
 int rc=0;
 if(istone){if(play_tone(fd)){perror("PCM");rc=1;}}
 else {
  uint8_t b[512];size_t n;
  while((n=fread(b,1,sizeof(b),in))>0){
   if(n&1){fprintf(stderr,"Incomplete 16-bit sample\n");rc=1;break;}
   if(write_all(fd,b,n)){perror("PCM");rc=1;break;}
  }
  if(ferror(in)){perror("input");rc=1;}if(in!=stdin)fclose(in);
 }
 if(close(fd)){perror("close");rc=1;}return rc;
}
