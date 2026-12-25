// What servers' configures ask by running a program (APR's and httpd's checks, mostly), measured as config-site.c does.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/resource.h>
#include <sys/socket.h>

// A TCP listener on loopback and a connection it accepted, with `option` set on the listener (0: none).
static int accepted_from(int option, int nonblocking) {
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t length = sizeof at;
	int listener = socket(AF_INET, SOCK_STREAM, 0), client = socket(AF_INET, SOCK_STREAM, 0), on = 1;
	if (option) setsockopt(listener, IPPROTO_TCP, option, &on, sizeof on);
	if (bind(listener, (struct sockaddr *)&at, sizeof at) || listen(listener, 1) || getsockname(listener, (struct sockaddr *)&at, &length)) return -1;
	if (connect(client, (struct sockaddr *)&at, sizeof at)) return -1;
	if (nonblocking) fcntl(listener, F_SETFL, O_NONBLOCK);
	return accept(listener, NULL, NULL);
}

// Whether a mutex in shared memory holds between a parent and its child; a robust one also tells of an owner that ended.
static int shared_mutex(int robust) {
	pthread_mutex_t *mutex = mmap(NULL, sizeof *mutex, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	pthread_mutexattr_t kind;
	if (mutex == MAP_FAILED) return 0;
	pthread_mutexattr_init(&kind);
	if (pthread_mutexattr_setpshared(&kind, PTHREAD_PROCESS_SHARED)) return 0;
	if (robust && pthread_mutexattr_setrobust(&kind, PTHREAD_MUTEX_ROBUST)) return 0;
	if (pthread_mutex_init(mutex, &kind) || pthread_mutex_lock(mutex)) return 0;
	pid_t child = fork();
	if (child == 0) {
		if (pthread_mutex_trylock(mutex) != EBUSY || pthread_mutex_lock(mutex)) _exit(1);
		if (!robust) pthread_mutex_unlock(mutex);
		_exit(0);
	}
	usleep(100000);
	pthread_mutex_unlock(mutex);
	int status = 1;
	waitpid(child, &status, 0);
	if (child < 0 || status != 0) return 0;
	return !robust || pthread_mutex_lock(mutex) == EOWNERDEAD;
}

static void servers(void) {
	int set = epoll_create(1), ends[2], on = 1;
	struct epoll_event event = { .events = EPOLLIN }, out;
	yes("apr_cv_epoll", set >= 0 && pipe(ends) == 0 && epoll_ctl(set, EPOLL_CTL_ADD, ends[0], &event) == 0);
	yes("apr_cv_epoll_create1", epoll_create1(EPOLL_CLOEXEC) >= 0);
	struct timespec before, after;
	clock_gettime(CLOCK_MONOTONIC, &before);
	int ready = epoll_wait(set, &out, 1, 50);
	clock_gettime(CLOCK_MONOTONIC, &after);
	yes("apr_cv_epoll_wait_has_reliable_timeout", ready == 0 && (after.tv_sec - before.tv_sec) * 1000 + (after.tv_nsec - before.tv_nsec) / 1000000 >= 50);
	yes("apr_cv_dup3", dup3(0, 100, O_CLOEXEC) == 100 && fcntl(100, F_GETFD) == FD_CLOEXEC);
	int accepted = -1;
	{
		struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
		socklen_t length = sizeof at;
		int listener = socket(AF_INET, SOCK_STREAM, 0), client = socket(AF_INET, SOCK_STREAM, 0);
		if (!bind(listener, (struct sockaddr *)&at, sizeof at) && !listen(listener, 1) && !getsockname(listener, (struct sockaddr *)&at, &length) &&
		    !connect(client, (struct sockaddr *)&at, sizeof at))
			accepted = accept4(listener, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
	}
	yes("apr_cv_accept4", accepted >= 0 && (fcntl(accepted, F_GETFL) & O_NONBLOCK) && fcntl(accepted, F_GETFD) == FD_CLOEXEC);
	int sock = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
	yes("apr_cv_sock_cloexec", sock >= 0 && fcntl(sock, F_GETFD) == FD_CLOEXEC);
	yes("apr_cv_process_shared_works", shared_mutex(0));
	yes("apr_cv_mutex_robust_shared", shared_mutex(1));
	pthread_mutexattr_t kind;
	pthread_mutex_t recursive;
	pthread_mutexattr_init(&kind);
	pthread_mutexattr_settype(&kind, PTHREAD_MUTEX_RECURSIVE);
	yes("apr_cv_mutex_recursive", !pthread_mutex_init(&recursive, &kind) && !pthread_mutex_lock(&recursive) && !pthread_mutex_lock(&recursive));
	yes("apr_cv_tcp_nodelay_with_cork", !setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on) && !setsockopt(sock, IPPROTO_TCP, TCP_CORK, &on, sizeof on));
	struct addrinfo hints = { .ai_flags = AI_ADDRCONFIG, .ai_socktype = SOCK_STREAM }, *found = NULL;
	yes("apr_cv_gai_addrconfig", getaddrinfo("localhost", NULL, &hints, &found) == 0);
	int plain = accepted_from(0, 1);
	yes("ac_cv_o_nonblock_inherited", plain >= 0 && (fcntl(plain, F_GETFL) & O_NONBLOCK) != 0);
	int hurried = accepted_from(TCP_NODELAY, 0), got = 0;
	socklen_t size = sizeof got;
	yes("ac_cv_tcp_nodelay_inherited", hurried >= 0 && !getsockopt(hurried, IPPROTO_TCP, TCP_NODELAY, &got, &size) && got);
	sem_t *named = sem_open("/config-site", O_CREAT, 0600, 1);
	yes("ac_cv_func_sem_open", named != SEM_FAILED);
	sem_unlink("/config-site");
	yes("ac_cv_negative_eai", getaddrinfo("localhost", "no such service", NULL, &found) < 0);
	char host[NI_MAXHOST], service[NI_MAXSERV];
	struct sockaddr_in local = { .sin_family = AF_INET, .sin_port = htons(80), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	yes("ac_cv_working_getaddrinfo", getaddrinfo("127.0.0.1", "80", NULL, &found) == 0 && found != NULL);
	yes("ac_cv_working_getnameinfo", getnameinfo((struct sockaddr *)&local, sizeof local, host, sizeof host, service, sizeof service, NI_NUMERICHOST | NI_NUMERICSERV) == 0);
	char message[80];
	yes("ac_cv_strerror_r_rc_int", _Generic(strerror_r(ENOENT, message, sizeof message), int: 1, default: 0));
	struct rlimit files;
	yes("ac_cv_struct_rlimit", getrlimit(RLIMIT_NOFILE, &files) == 0);
	yes("ap_cv_void_ptr_lt_long", sizeof(void *) < sizeof(long));
	uint32_t word = 0;
	uint64_t wide = 0;
	int builtins = __sync_add_and_fetch(&word, 1) == 1 && __atomic_add_fetch(&word, 1, __ATOMIC_SEQ_CST) == 2;
	int builtins64 = __sync_add_and_fetch(&wide, 1) == 1 && __atomic_add_fetch(&wide, 1, __ATOMIC_SEQ_CST) == 2;
	yes("ap_cv_atomic_builtins", builtins);
	yes("ap_cv__atomic_builtins", builtins);
	yes("ap_cv_atomic_builtins64", builtins64);
	yes("ap_cv__atomic_builtins64", builtins64);
	int zero = open("/dev/zero", O_RDWR);
	void *page = mmap(0, sizeof(void *), PROT_READ | PROT_WRITE, MAP_SHARED, zero, 0);
	yes("ac_cv_mmap__dev_zero", zero >= 0 && page != MAP_FAILED && !munmap(page, sizeof(void *)));
}
