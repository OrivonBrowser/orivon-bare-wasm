// The network card's calls: nothing of the computer's network is changed, each answers as Wasmer does on an ordinary one.
// linux: no, these are WASIX's own calls
// covers: w:port_bridge w:port_unbridge w:port_dhcp_acquire w:port_mac w:port_addr_add w:port_addr_remove w:port_addr_clear
// covers: w:port_addr_list w:port_gateway_set w:port_route_add w:port_route_remove w:port_route_clear w:port_route_list
#include "w.h"
#include <wasi/api_wasix.h>

static uint32_t n;
int main (void) {
  __wasi_addr_t ip; __wasi_addr_cidr_t cidr; __wasi_option_timestamp_t none = {0}; __wasi_addr_t odd;
  memset(&ip, 0, sizeof ip); ip.tag = 1; memset(&cidr, 0, sizeof cidr); cidr.tag = 1; memset(&odd, 0, sizeof odd); odd.tag = 9;
  CHK("bridge", w_port_bridge(P("net"), 3, P("token"), 5, 1), ERR(NOTSUP));
  CHK("bridge odd security", w_port_bridge(P("net"), 3, P("token"), 5, 3), ERR(INVAL));
  CHKF("bridge name past end", w_port_bridge(BADP, 3, P("t"), 1, 1));
  CHK("unbridge", w_port_unbridge(), ERR(NOTSUP)); CHK("dhcp", w_port_dhcp_acquire(), ERR(NOTSUP));
  uint8_t mac[8]; CHK("mac", w_port_mac(P(mac)), ERR(NOTSUP));
  CHK("addr_add", w_port_addr_add(P(&cidr)), ERR(NOTSUP)); CHK("addr_remove", w_port_addr_remove(P(&ip)), ERR(NOTSUP));
  CHK("addr_remove odd", w_port_addr_remove(P(&odd)), ERR(INVAL)); CHKF("addr_add past end", w_port_addr_add(BADP)); CHKF("addr_remove past end", w_port_addr_remove(BADP));
  CHK("addr_clear", w_port_addr_clear(), ERR(NOTSUP));
  static __wasi_addr_cidr_t list[32]; uint32_t count = 32;
  CHK("addr_list", w_port_addr_list(P(list), P(&count)), 0); CHKT("an address", count >= 1 && count <= 32);
  int loop = 0; for (uint32_t i = 0; i < count && i < 32; i++) if (list[i].tag == 1 && *((uint8_t *)&list[i] + 2) == 127) loop = 1; CHKT("the loopback among them", loop);
  uint32_t have = count; count = 0; CHK("no room", w_port_addr_list(P(list), P(&count)), ERR(OVERFLOW)); CHK("says how many", count, have);
  CHKF("count past end", w_port_addr_list(P(list), BADP)); count = 32; CHKF("list past end", w_port_addr_list(BADP, P(&count)));
  CHK("gateway", w_port_gateway_set(P(&ip)), ERR(NOTSUP)); CHK("gateway odd", w_port_gateway_set(P(&odd)), ERR(INVAL)); CHKF("gateway past end", w_port_gateway_set(BADP));
  CHK("route_add", w_port_route_add(P(&cidr), P(&ip), P(&none), P(&none)), ERR(NOTSUP)); CHKF("route_add past end", w_port_route_add(BADP, P(&ip), P(&none), P(&none)));
  CHK("route_remove", w_port_route_remove(P(&ip)), ERR(NOTSUP)); CHK("route_clear", w_port_route_clear(), ERR(NOTSUP));
  count = 4; CHK("route_list", w_port_route_list(P(list), P(&count)), ERR(NOTSUP)); CHKF("route_list count past end", w_port_route_list(P(list), BADP));
  done(); return 0;
}
