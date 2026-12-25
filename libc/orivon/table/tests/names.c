// The name service calls no other area's test makes: DNS messages, the network and login tables.
#define _GNU_SOURCE
#include <arpa/nameser.h>
#include <netdb.h>
#include <netinet/ether.h>
#include <netinet/in.h>
#include <resolv.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <utmp.h>
#include <utmpx.h>
#include "say.h"

int main(void) {
  unsigned char wire[64];
  unsigned char *at = wire;
  ns_put16(0x1234, at);
  ns_put32(0x01020304, at + 2);
  printf("ns_get %x %lx\n", ns_get16(at), (unsigned long)ns_get32(at + 2));
  static const unsigned char name[] = { 3, 'w', 'w', 'w', 2, 'i', 'o', 0 };
  printf("ns_name_uncompress %d\n", ns_name_uncompress(name, name + sizeof name, name, (char *)wire, sizeof wire));
  printf("name %s\n", wire);
  static const unsigned char record[] = { 1, 'a', 0, 0, 1, 0, 1, 0, 0, 0, 9, 0, 4, 1, 2, 3, 4 };
  printf("ns_skiprr %d\n", ns_skiprr(record, record + sizeof record, ns_s_an, 1));
  res_init();
  unsigned char query[512], answer[512];
  int n = res_mkquery(QUERY, "host.invalid", C_IN, T_A, 0, 0, 0, query, sizeof query);
  printf("res_mkquery %d\n", n > 12);
  printf("res_send answers %d\n", res_send(query, n, answer, sizeof answer) > 12);
  printf("res_querydomain %d\n", res_querydomain("localhost", 0, C_IN, T_A, answer, sizeof answer) > 12);
  printf("res_search %d\n", res_search("localhost.", C_IN, T_A, answer, sizeof answer) > 12);
  setnetent(1);
  struct netent *net = getnetent();
  printf("getnetent %s\n", net == 0 || net->n_name != 0 ? "answers" : "bad");
  endnetent();
  printf("getnetbyaddr of nothing %d\n", getnetbyaddr(0xfefefe, AF_INET) == 0);
  struct ether_addr address;
  char host[256];
  printf("ether_line %d", ether_line("08:00:20:00:61:ca pal", &address, host));
  printf(" %s %02x\n", host, address.ether_addr_octet[5]);
  char file[] = "/tmp/table-names-XXXXXX";
  close(mkstemp(file));
  utmpname(file);
  struct utmp entry = { .ut_type = USER_PROCESS, .ut_pid = 42 };
  strcpy(entry.ut_id, "t1");
  strcpy(entry.ut_line, "pts/9");
  strcpy(entry.ut_user, "someone");
  setutent();
  printf("pututline %d\n", pututline(&entry) != 0);
  setutent();
  struct utmp key = { .ut_type = USER_PROCESS };
  strcpy(key.ut_id, "t1");
  struct utmp *found = getutid(&key);
  printf("getutid %s\n", found ? found->ut_user : "none");
  setutent();
  memset(&key, 0, sizeof key);
  strcpy(key.ut_line, "pts/9");
  found = getutline(&key);
  printf("getutline %s\n", found ? found->ut_user : "none");
  endutent();
  updwtmp(file, &entry);
  setutent();
  int lines = 0;
  while (getutent()) lines++;
  printf("updwtmp added %d\n", lines == 2);
  endutent();
  unlink(file);
  char login[64] = "";
  // With no login terminal Linux has no name; the call is made either way.
  getlogin_r(login, sizeof login);
  cuserid(0);
  printf("getlogin_r and cuserid return\n");
  setusershell();
  char *shell = getusershell();
  printf("shells %s\n", shell && shell[0] == '/' ? "listed" : "none");
  endusershell();
  return 0;
}
