# System V objects, POSIX message queues and named semaphores

| name | state | what a program sees |
|---|---|---|
| `semget`, `semop`, `semtimedop`, `semctl` | different | As on Linux, between a program and those it starts; two separate `spawn` calls share no set. |
| `msgget`, `msgsnd`, `msgrcv`, `msgctl` | different | As on Linux, between a program and those it starts; two separate `spawn` calls share no queue. |
| `ftok` | full | A key from a file's device and inode, as on Linux. |
| `mq_open`, `mq_close`, `mq_unlink`, `mq_getattr`, `mq_setattr` | different | As on Linux with an ordinary user's limits, between a program and those it starts. |
| `mq_send`, `mq_timedsend`, `mq_receive`, `mq_timedreceive` | full | Priorities, time limits, blocking and `poll` or `epoll` on the descriptor work as on Linux. |
| `mq_notify` | full | By signal or by a new thread, once, when a message reaches an empty queue. |
| `sem_open`, `sem_close`, `sem_unlink` | different | Shared through `fork` and `exec` as on Linux; no file appears in `/dev/shm`, and separate `spawn` calls share nothing. |
| `sys/ipc.h`, `sys/sem.h`, `sys/msg.h` | full | Installed, with `MSG_COPY`. |
| `mqueue.h` | full | Every function it declares works. |
| `/dev/mqueue` | full | Lists the queues; reading one says its size and notification, and removing it unlinks the queue. |
| Objects across separate `spawn` calls | different | System V objects, queues and named semaphores belong to a program and those it starts; separate `spawn` calls each have their own. |
| Named semaphore descriptors | full | `exec` closes them and `fork` shares them; `sem_unlink` of a name that cannot exist answers ENOENT. |
| `/proc/sysvipc/msg`, `sem`, `shm` | full | Lists the System V objects of the program family, under the headings Linux writes. |
