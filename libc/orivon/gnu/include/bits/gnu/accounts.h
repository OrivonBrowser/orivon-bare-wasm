/* The walks through the account files that answer in the caller's memory. Included by <pwd.h>, <grp.h> and <shadow.h>. */
#if defined(_PWD_H) && !defined(__orivon_pwd_r)
#define __orivon_pwd_r
#define NSS_BUFLEN_PASSWD 1024
int getpwent_r(struct passwd *__restrict, char *__restrict, size_t, struct passwd **__restrict);
#ifdef _GNU_SOURCE
int fgetpwent_r(FILE *__restrict, struct passwd *__restrict, char *__restrict, size_t, struct passwd **__restrict);
#endif
#endif
#if defined(_GRP_H) && !defined(__orivon_grp_r)
#define __orivon_grp_r
#define NSS_BUFLEN_GROUP 1024
#ifdef _GNU_SOURCE
int getgrent_r(struct group *__restrict, char *__restrict, size_t, struct group **__restrict);
int fgetgrent_r(FILE *__restrict, struct group *__restrict, char *__restrict, size_t, struct group **__restrict);
#endif
#endif
#if defined(_SHADOW_H) && !defined(__orivon_spwd_r)
#define __orivon_spwd_r
int getspent_r(struct spwd *__restrict, char *__restrict, size_t, struct spwd **__restrict);
int fgetspent_r(FILE *__restrict, struct spwd *__restrict, char *__restrict, size_t, struct spwd **__restrict);
int sgetspent_r(const char *__restrict, struct spwd *__restrict, char *__restrict, size_t, struct spwd **__restrict);
#endif
