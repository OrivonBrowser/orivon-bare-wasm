/* The walks through the tables of names that answer in the caller's memory, and glibc's constants. */
#define NETDB_INTERNAL (-1)
#define NETDB_SUCCESS 0
int getservent_r(struct servent *__restrict, char *__restrict, size_t, struct servent **__restrict);
int getprotoent_r(struct protoent *__restrict, char *__restrict, size_t, struct protoent **__restrict);
int getnetent_r(struct netent *__restrict, char *__restrict, size_t, struct netent **__restrict, int *__restrict);
int getnetbyname_r(const char *__restrict, struct netent *__restrict, char *__restrict, size_t, struct netent **__restrict, int *__restrict);
int getnetbyaddr_r(uint32_t, int, struct netent *__restrict, char *__restrict, size_t, struct netent **__restrict, int *__restrict);
int gethostent_r(struct hostent *__restrict, char *__restrict, size_t, struct hostent **__restrict, int *__restrict);
/* No netgroups are configured, as innetgr() says too. */
int setnetgrent(const char *);
void endnetgrent(void);
int getnetgrent(char **__restrict, char **__restrict, char **__restrict);
int getnetgrent_r(char **__restrict, char **__restrict, char **__restrict, char *__restrict, size_t);
