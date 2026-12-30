// Run by hand in a tab with a fork build; the time of each batch shows what grows with the count.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static void*f(void*a){return a;}
int main(int c,char**v){setvbuf(stdout,0,_IOLBF,0);int n=c>1?atoi(v[1]):100000,det=c>2;double t=now();int bad=0;
for(int i=1;i<=n;i++){pthread_t th;pthread_attr_t a;pthread_attr_init(&a);if(det)pthread_attr_setdetachstate(&a,PTHREAD_CREATE_DETACHED);
int e=pthread_create(&th,&a,f,(void*)(long)i);if(e){bad++;printf("create %d: %s\n",i,strerror(e));if(bad>5)break;usleep(1000);continue;}
if(!det){void*r;if(pthread_join(th,&r)||r!=(void*)(long)i)bad++;}
if(i%(n/10)==0){printf("%d: %.2f ms each, brk %ld\n",i,(now()-t)*1000/(n/10),(long)sbrk(0));t=now();}}
printf("done bad %d\n",bad);}
