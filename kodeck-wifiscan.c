
/* Local, fixed-purpose Wi-Fi scan service. No network listener, no shell input. */
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <poll.h>
#define SOCK "/run/kodeck-ui/scan.sock"
static volatile sig_atomic_t running=1;
static void stop(int s){(void)s;running=0;}
static int flagget(void){int fd=socket(AF_INET,SOCK_DGRAM,0);struct ifreq i={0};strcpy(i.ifr_name,"espsta0");int r=fd<0?-1:ioctl(fd,SIOCGIFFLAGS,&i);if(fd>=0)close(fd);return r==0?i.ifr_flags:-1;}
static void down_if_needed(int prior){if(prior<0||(prior&IFF_UP))return;int fd=socket(AF_INET,SOCK_DGRAM,0);if(fd<0)return;struct ifreq i={0};strcpy(i.ifr_name,"espsta0");if(!ioctl(fd,SIOCGIFFLAGS,&i)){i.ifr_flags&=~IFF_UP;ioctl(fd,SIOCSIFFLAGS,&i);}close(fd);}
static int childscan(const char *n){
 int fd=atoi(n);if(fd<3)return 1;
 if(dup2(fd,STDOUT_FILENO)<0)return 1;
 close(fd);
 int null=open("/dev/null",O_RDWR);if(null>=0){dup2(null,STDIN_FILENO);dup2(null,STDERR_FILENO);if(null>2)close(null);}
 char *const av[]={"/usr/bin/dash","/usr/bin/wifi","scan","--tsv",NULL};
 char *const env[]={"PATH=/usr/sbin:/usr/bin:/sbin:/bin","LANG=C","LC_ALL=C",NULL};
 execve(av[0],av,env);return 127;
}
static void scan(int c){
 int prior=flagget(), f[2];
 if(prior<0||pipe(f)){send(c,"ERROR interface\n",16,MSG_NOSIGNAL);return;}
 fcntl(f[0],F_SETFD,FD_CLOEXEC);
 char num[16];snprintf(num,sizeof num,"%d",f[1]);
 char *const av[]={"/proc/self/exe","--child",num,NULL};char *const env[]={"PATH=/usr/sbin:/usr/bin:/sbin:/bin",NULL};
 pid_t p=vfork();if(!p){execve(av[0],av,env);_exit(127);}close(f[1]);
 if(p<0){close(f[0]);send(c,"ERROR spawn\n",12,MSG_NOSIGNAL);return;}
 struct pollfd a={.fd=f[0],.events=POLLIN};char buf[256];size_t sent=0;int remaining=25000;
 while(remaining>0){
  int r=poll(&a,1,1000);remaining-=1000;
  if(r<0&&errno==EINTR)continue;
  if(r>0){ssize_t n=read(f[0],buf,sizeof buf);if(n<=0)break;if(sent<8192){send(c,buf,(size_t)n,MSG_NOSIGNAL);sent+=(size_t)n;}}
 }
 if(remaining<=0)kill(p,SIGTERM);
 close(f[0]);int status=0;waitpid(p,&status,0);down_if_needed(prior);
 if(!WIFEXITED(status)||WEXITSTATUS(status))send(c,"\nERROR scan\n",12,MSG_NOSIGNAL);else send(c,"\nDONE\n",6,MSG_NOSIGNAL);
}
int main(int argc,char**argv){
 if(argc==3&&!strcmp(argv[1],"--child"))return childscan(argv[2]);
 if(geteuid()!=0)return 1;
 signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGPIPE,SIG_IGN);
 if(mkdir("/run/kodeck-ui",0750)&&errno!=EEXIST)return 2;
 if(chown("/run/kodeck-ui",0,1000)||chmod("/run/kodeck-ui",0750))return 3;
 struct sockaddr_un a={.sun_family=AF_UNIX};strcpy(a.sun_path,SOCK);
 int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);if(fd<0)return 4;
 unlink(SOCK);if(bind(fd,(struct sockaddr*)&a,sizeof a)||chown(SOCK,0,1000)||chmod(SOCK,0660)||listen(fd,2))return 5;
 while(running){
  struct pollfd p={fd,POLLIN,0};if(poll(&p,1,500)<=0)continue;
  int c=accept(fd,NULL,NULL);if(c<0)continue;
  fcntl(c,F_SETFD,FD_CLOEXEC);
  struct ucred cr;socklen_t n=sizeof cr;char cmd=0;struct timeval t={2,0};
  setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);setsockopt(c,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
  if(!getsockopt(c,SOL_SOCKET,SO_PEERCRED,&cr,&n)&&cr.uid==1000&&read(c,&cmd,1)==1&&cmd=='S')scan(c);
  close(c);
 }
 close(fd);unlink(SOCK);return 0;
}

