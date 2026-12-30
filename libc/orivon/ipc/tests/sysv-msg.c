// build: fork
// covers: f:getpid f:msgctl f:msgget f:msgrcv f:msgsnd
#include "common.h"
#include <sys/ipc.h>
#include <sys/msg.h>

struct m { long type; char text[64]; };

static void send(int id, long type, const char *text)
{
	struct m m = {type};
	strcpy(m.text, text);
	if (msgsnd(id, &m, strlen(text) + 1, IPC_NOWAIT)) say("send", -1);
}

static void take(int id, const char *what, long type, int flags, size_t max)
{
	struct m m = {0, ""};
	ssize_t n = msgrcv(id, &m, max, type, flags | IPC_NOWAIT);
	if (n < 0) say(what, n);
	else printf("%s: %zd type %ld %.*s\n", what, n, m.type, (int)n, m.text);
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	say("get absent", msgget(0x6f726962, 0));
	int id = msgget(IPC_PRIVATE, 0600);
	say("create", id >= 0);
	send(id, 3, "three");
	send(id, 1, "one");
	send(id, 2, "two");
	send(id, 1, "one again");
	struct msqid_ds ds;
	say("stat", msgctl(id, IPC_STAT, &ds));
	printf("num %lu bytes %lu limit %lu lspid %d times %d %d\n", (unsigned long)ds.msg_qnum, (unsigned long)ds.msg_cbytes, (unsigned long)ds.msg_qbytes, ds.msg_lspid == getpid(), ds.msg_stime > 0, ds.msg_rtime == 0);
	take(id, "except 3", 3, MSG_EXCEPT, 64);
	take(id, "lowest to 2", -2, 0, 64);
	take(id, "type 3 short", 3, 0, 2);
	take(id, "type 3 cut", 3, MSG_NOERROR, 2);
	take(id, "no type 7", 7, 0, 64);
	take(id, "copy 0", 0, MSG_COPY, 64);
	take(id, "copy past", 5, MSG_COPY, 64);
	take(id, "first", 0, 0, 64);
	take(id, "next", 0, 0, 64);
	take(id, "empty", 0, 0, 64);
	struct m m = {0, "x"};
	say("type zero", msgsnd(id, &m, 1, 0));
	m.type = 1;
	say("too long", msgsnd(id, &m, 9000, 0));
	say("empty message", msgsnd(id, &m, 0, 0));
	take(id, "empty taken", 0, 0, 64);
	say("bad id", msgsnd(99999999, &m, 1, 0));

	ds.msg_qbytes = 100000;
	say("raise limit", msgctl(id, IPC_SET, &ds));
	ds.msg_qbytes = 8;
	say("lower limit", msgctl(id, IPC_SET, &ds));
	say("fits", msgsnd(id, &m, 8, IPC_NOWAIT));
	say("full", msgsnd(id, &m, 1, IPC_NOWAIT));
	pid_t p = fork();
	if (p == 0) {
		m.type = 2;
		say("child sends once there is room", msgsnd(id, &m, 2, 0));
		_exit(0);
	}
	usleep(50000);
	struct m drained;
	ssize_t n = msgrcv(id, &drained, 64, 0, IPC_NOWAIT);
	waitpid(p, 0, 0);
	printf("drained %zd type %ld\n", n, drained.type);
	take(id, "from child", 2, 0, 64);

	p = fork();
	if (p == 0) {
		struct m in;
		ssize_t n = msgrcv(id, &in, sizeof in.text, 9, 0);
		printf("child got %zd type %ld %s\n", n, in.type, in.text);
		_exit(0);
	}
	usleep(50000);
	send(id, 8, "not that");
	send(id, 9, "that");
	waitpid(p, 0, 0);
	take(id, "left", 0, 0, 64);

	catch_alarm();
	alarm(1);
	say("interrupted", msgrcv(id, &m, 4, 0, 0));
	p = fork();
	if (p == 0) {
		say("waiter", msgrcv(id, &m, 4, 0, 0));
		_exit(0);
	}
	usleep(100000);
	int removed = msgctl(id, IPC_RMID, 0);
	waitpid(p, 0, 0);
	say("rmid", removed);
	say("gone", msgsnd(id, &m, 1, 0));
	id = msgget(IPC_PRIVATE, 0200);
	say("write only", msgsnd(id, &m, 1, 0));
	say("write only receive", msgrcv(id, &m, 4, 0, IPC_NOWAIT));
	say("write only stat", msgctl(id, IPC_STAT, &ds));
	struct msginfo info;
	say("info", msgctl(0, IPC_INFO, (void *)&info) >= 0);
	printf("max %d mnb %d\n", info.msgmax, info.msgmnb);
	msgctl(id, IPC_RMID, 0);
	return 0;
}
