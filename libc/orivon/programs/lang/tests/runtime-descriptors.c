// What a language runtime checks of the descriptors it opens: close-on-exec, the wrong direction, and calls on no file.
// build: fork
// covers: f:dup3 f:fcntl f:fpathconf f:pathconf f:sched_getparam f:sched_getscheduler f:stat f:timerfd_create f:timerfd_gettime f:timerfd_settime
// covers: f:write
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <sys/socket.h>
#include <sys/signalfd.h>
#include <sys/epoll.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#include <sys/sysmacros.h>
#include <sys/stat.h>
#include <sched.h>
#include <string.h>
#include <signal.h>
static void fd(const char*n,int f){printf("%s: %d\n",n,f<0?-errno:fcntl(f,F_GETFD));}
int main(){int p[2];pipe(p);
printf("dup3 %d", dup3(p[0],20,O_CLOEXEC)); printf(" %d\n",fcntl(20,F_GETFD));
fd("eventfd",eventfd(1,EFD_CLOEXEC));
fd("timerfd",timerfd_create(CLOCK_REALTIME,TFD_CLOEXEC));
sigset_t s;sigemptyset(&s);fd("signalfd",signalfd(-1,&s,SFD_CLOEXEC));
fd("epoll",epoll_create1(EPOLL_CLOEXEC));
fd("inotify",inotify_init1(IN_CLOEXEC));
fd("memfd",memfd_create("x",MFD_CLOEXEC));
fd("socket",socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0));
int sp[2];socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,sp);fd("socketpair",sp[0]);
int q[2];pipe2(q,O_CLOEXEC);fd("pipe2",q[1]);
fd("open",open("/tmp",O_RDONLY|O_CLOEXEC));
fd("dupfd",fcntl(p[0],F_DUPFD_CLOEXEC,30));
ssize_t n=write(p[0],"x",1);int e=errno;printf("write to read end %zd %d\n",n,e==EBADF);
n=read(p[1],q,1);e=errno;printf("read from write end %zd %d\n",n,e==EBADF);
struct itimerspec it={.it_interval={0,1000000}},o;int t=timerfd_create(CLOCK_REALTIME,0);timerfd_settime(t,0,&it,0);timerfd_gettime(t,&o);printf("disarmed timer interval %ld value %ld\n",o.it_interval.tv_nsec,o.it_value.tv_nsec);
struct sched_param sp2;int r=sched_getparam(0,&sp2);printf("getparam %d %d policy %d\n",r,r?errno:sp2.sched_priority,sched_getscheduler(0));
errno=0;long v=fpathconf(-1,_PC_NAME_MAX);printf("fpathconf %ld %d\n",v,errno==EBADF);
long a1=pathconf(".",_PC_NAME_MAX);errno=0;long a2=pathconf("/none/such",_PC_NAME_MAX);int e2=errno;printf("pathconf %ld %ld %d\n",a1,a2,e2==ENOENT);
errno=0;v=fpathconf(999,_PC_NAME_MAX);printf("fpathconf %ld %d\n",v,errno==EBADF);
struct stat st;stat(".",&st);printf("major ok %d\n",(int)major(st.st_dev)>=0 && (int)minor(st.st_dev)>=0);
return 0;}
