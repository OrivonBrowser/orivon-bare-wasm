/* GAPS: what the library's header has not yet, with Linux's numbers. */
#include_next <linux/rtnetlink.h>
#ifndef _GAPS_RTNETLINK_H
#define _GAPS_RTNETLINK_H
#define RTMGRP_IPV4_ROUTE 0x40
#define RTMGRP_IPV6_ROUTE 0x400
struct ifa_cacheinfo { uint32_t ifa_prefered, ifa_valid, cstamp, tstamp; };
#define IFA_F_TEMPORARY 0x01
#define IFA_F_DEPRECATED 0x20
#define IFA_F_TENTATIVE 0x40
struct ndmsg { uint8_t ndm_family, ndm_pad1; uint16_t ndm_pad2; int32_t ndm_ifindex; uint16_t ndm_state; uint8_t ndm_flags, ndm_type; };
enum { NDA_UNSPEC, NDA_DST, NDA_LLADDR };
#define NUD_INCOMPLETE 0x01
#define NUD_FAILED 0x20
#define NUD_NOARP 0x40
#define NUD_PERMANENT 0x80
#endif
