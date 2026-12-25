# wakeup: no wake is lost

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| `sem_timedwait`, `pthread_cond_timedwait` and other timed waits | full | A deadline that is now or all but now times out; it used to wait for ever. |
| `vfork` in a program with threads | full | Takes no lock and runs no fork handler; a later `pthread_create` or `fork` no longer hangs. |
| Signal blocked just after it was sent | full | It waits as pending, and `sigwait` and `signalfd` find it. |
| Signal sent to a process whose chosen thread ends | full | The thread runs its handler before ending, or the signal stays pending for the process. |
| Signal arriving as a semaphore is posted | full | The interrupted waiter passes the wake on to another one. |
| New thread that changes its signal mask at once | full | It keeps the mask it set; the host used to overwrite it with the creator's, and its signals never came. |
| Masked waits: `epoll_pwait`, `ppoll`, `pselect` | full | A handler that runs while the time left is read ends the wait. |
| Removing many files | full | Each removal no longer hashes every cached record; thousands of unlinks take seconds, not minutes. |
| Signal to a thread that only computes | different | Its handler runs at the thread's next call to the host, not at once as on Linux. |
| Report of a stalled program | full | `ORIVON_WASIX_STALL=<seconds>` writes what every thread waits on once nothing has moved that long, and `wasix-run` at SIGUSR2. |
