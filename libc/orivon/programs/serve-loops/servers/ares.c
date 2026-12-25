// A name server and 200 lookups at once, both on c-ares: the server thread reads and writes DNS messages with
// c-ares' own parser, and the lookups go through a channel that drives its sockets on an event thread.
#include <ares.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

enum { LOOKUPS = 200 };
static int right, done;

static void *serve(void *arg) {
	int fd = *(int *)arg;
	for (;;) {
		unsigned char query[512], *reply = 0; size_t length = 0;
		struct sockaddr_in from; socklen_t size = sizeof from;
		ssize_t n = recvfrom(fd, query, sizeof query, 0, (struct sockaddr *)&from, &size);
		if (n <= 0) return 0;
		ares_dns_record_t *asked = 0, *answer = 0; const char *name; ares_dns_rec_type_t type; ares_dns_class_t class;
		if (ares_dns_parse(query, n, 0, &asked) || ares_dns_record_query_get(asked, 0, &name, &type, &class)) continue;
		ares_dns_record_create(&answer, ares_dns_record_get_id(asked), ARES_FLAG_QR | ARES_FLAG_AA | ARES_FLAG_RD | ARES_FLAG_RA, ARES_OPCODE_QUERY, ARES_RCODE_NOERROR);
		ares_dns_record_query_add(answer, name, type, class);
		if (type == ARES_REC_TYPE_A) {
			ares_dns_rr_t *rr = 0; struct in_addr address; int host = 0;
			sscanf(name, "host%d.", &host);
			address.s_addr = htonl(0x0a000000 | host);
			ares_dns_record_rr_add(&rr, answer, ARES_SECTION_ANSWER, name, ARES_REC_TYPE_A, ARES_CLASS_IN, 60);
			ares_dns_rr_set_addr(rr, ARES_RR_A_ADDR, &address);
		}
		if (!ares_dns_write(answer, &reply, &length)) sendto(fd, reply, length, 0, (struct sockaddr *)&from, size);
		ares_free_string(reply); ares_dns_record_destroy(asked); ares_dns_record_destroy(answer);
	}
}
static void found(void *arg, int status, int timeouts, struct ares_addrinfo *info) {
	int host = (int)(long)arg;
	done++;
	if (status == ARES_SUCCESS && info->nodes && ((struct sockaddr_in *)info->nodes->ai_addr)->sin_addr.s_addr == htonl(0x0a000000 | host)) right++;
	else if (status != ARES_SUCCESS && done < 4) printf("lookup %d: %s\n", host, ares_strerror(status));
	ares_freeaddrinfo(info);
}

int main(void) {
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t length = sizeof at; int fd = socket(AF_INET, SOCK_DGRAM, 0), buffer = 1 << 20;
	pthread_t thread; ares_channel_t *channel; char servers[64];
	struct ares_options options = { .timeout = 3000, .tries = 3, .evsys = ARES_EVSYS_DEFAULT };
	setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &buffer, sizeof buffer);
	if (bind(fd, (struct sockaddr *)&at, sizeof at) || getsockname(fd, (struct sockaddr *)&at, &length)) { perror("bind"); return 1; }
	pthread_create(&thread, 0, serve, &fd);
	ares_library_init(ARES_LIB_INIT_ALL);
	if (ares_init_options(&channel, &options, ARES_OPT_TIMEOUTMS | ARES_OPT_TRIES | ARES_OPT_EVENT_THREAD)) { printf("init failed\n"); return 1; }
	snprintf(servers, sizeof servers, "127.0.0.1:%d", ntohs(at.sin_port));
	ares_set_servers_ports_csv(channel, servers);
	for (int host = 1; host <= LOOKUPS; host++) {
		char name[64]; struct ares_addrinfo_hints hints = { .ai_family = AF_INET };
		snprintf(name, sizeof name, "host%d.example.test", host);
		ares_getaddrinfo(channel, name, 0, &hints, found, (void *)(long)host);
	}
	ares_queue_wait_empty(channel, 30000);
	printf("lookups %d right %d\n", done, right);
	ares_destroy(channel);
	ares_library_cleanup();
	return right == LOOKUPS ? 0 : 1;
}
