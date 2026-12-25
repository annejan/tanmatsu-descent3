#pragma once
#include <sys/socket.h>
#define IFF_UP 1
#define IFF_BROADCAST 2
#define IFF_LOOPBACK 8
#define IFNAMSIZ 16
struct ifreq { char ifr_name[IFNAMSIZ]; union { struct sockaddr ifr_addr; short ifr_flags; }; };
struct ifconf { int ifc_len; union { char *ifc_buf; struct ifreq *ifc_req; }; };
