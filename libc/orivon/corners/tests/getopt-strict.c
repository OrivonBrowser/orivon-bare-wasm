// build: eh
// flags: -std=c99 -U_GNU_SOURCE
// args: one -v two
// getopt from <getopt.h> alone moves operands aside in a program compiled for ISO C too.
// covers: f:getopt
#include <getopt.h>
#include <stdio.h>

int main(int argc, char **argv) {
  int c;
  while ((c = getopt(argc, argv, "v")) != -1) printf("option %c\n", c);
  while (optind < argc) printf("operand %s\n", argv[optind++]);
}
