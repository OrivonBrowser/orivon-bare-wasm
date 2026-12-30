// covers: f:semctl
// semctl's fourth argument as programs write it: a number, an array, a pointer to a struct, or a union semun.
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/ipc.h>
#include <sys/sem.h>
union semun { int val; struct semid_ds *buf; unsigned short *array; };
int main(){ int s=semget(IPC_PRIVATE,1,0600);
 int r=semctl(s,0,SETVAL,5); printf("int arg: r=%d val=%d\n",r,semctl(s,0,GETVAL));
 union semun u={.val=7}; r=semctl(s,0,SETVAL,u); printf("union arg: r=%d val=%d\n",r,semctl(s,0,GETVAL));
 struct semid_ds d; r=semctl(s,0,IPC_STAT,&d); printf("stat by pointer: r=%d n=%lu\n",r,r?0:(unsigned long)d.sem_nsems);
 unsigned short a[1]={3}; r=semctl(s,0,SETALL,a); printf("setall by array: r=%d val=%d\n",r,semctl(s,0,GETVAL));
 semctl(s,0,IPC_RMID); return 0;}
