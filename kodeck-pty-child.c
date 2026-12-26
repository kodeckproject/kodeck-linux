
#define _GNU_SOURCE
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=3)return 1;
 if(setsid()<0)return 2;
 int fd=open(argv[1],O_RDWR);if(fd<0)return 3;
 if(ioctl(fd,TIOCSCTTY,0)<0)return 4;
 for(int i=0;i<3;i++)if(dup2(fd,i)<0)return 5;
 if(fd>2)close(fd);
 setenv("TERM","xterm",1);setenv("PS1","$ ",1);setenv("LC_ALL","C",1);
 if(!strcmp(argv[2],"htop"))execl("/home/kodeck/htop","htop","-d","20",(char*)0);
 else if(!strcmp(argv[2],"fetch"))execl("/usr/bin/dash","dash","-c","kodeck-fetch; exec /usr/bin/dash -i",(char*)0);
 else execl("/usr/bin/dash","dash","-i",(char*)0);
 perror("launch");return 6;
}

