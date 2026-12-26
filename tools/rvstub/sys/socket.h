// Scout stub: declarations only, so the net code compiles for a size measure. Not a port file.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned int socklen_t;
struct sockaddr { unsigned char sa_len, sa_family; char sa_data[14]; };
struct in_addr { uint32_t s_addr; };
struct sockaddr_in { unsigned char sin_len, sin_family; uint16_t sin_port; struct in_addr sin_addr; char sin_zero[8]; };
struct addrinfo { int ai_flags, ai_family, ai_socktype, ai_protocol; socklen_t ai_addrlen; struct sockaddr* ai_addr; char* ai_canonname; struct addrinfo* ai_next; };
struct pollfd { int fd; short events, revents; };
#define AF_INET 2
#define AF_UNSPEC 0
#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define SOL_SOCKET 0xfff
#define SO_REUSEADDR 4
#define SO_ERROR 0x1007
#define IPPROTO_TCP 6
#define TCP_NODELAY 1
#define MSG_NOSIGNAL 0x20
#define POLLIN 1
#define POLLOUT 4
#define POLLERR 8
#define POLLHUP 16
#define INADDR_ANY 0u
#define INET_ADDRSTRLEN 16
int socket(int, int, int); int bind(int, const struct sockaddr*, socklen_t); int listen(int, int);
int accept(int, struct sockaddr*, socklen_t*); int connect(int, const struct sockaddr*, socklen_t);
int recv(int, void*, size_t, int); int send(int, const void*, size_t, int);
int setsockopt(int, int, int, const void*, socklen_t); int getsockopt(int, int, int, void*, socklen_t*);
int getsockname(int, struct sockaddr*, socklen_t*); int shutdown(int, int);
int poll(struct pollfd*, unsigned, int);
int getaddrinfo(const char*, const char*, const struct addrinfo*, struct addrinfo**); void freeaddrinfo(struct addrinfo*);
int inet_pton(int, const char*, void*); const char* inet_ntop(int, const void*, char*, socklen_t);
#ifndef htons
uint16_t htons(uint16_t); uint16_t ntohs(uint16_t); uint32_t htonl(uint32_t); uint32_t ntohl(uint32_t);
#endif
#define SHUT_RDWR 2
#define SHUT_WR 1
#define SHUT_RD 0
#ifdef __cplusplus
}
#endif
// additions for Descent 3 (scout stub)
#ifdef __cplusplus
extern "C" {
#endif
struct hostent { char *h_name; char **h_aliases; int h_addrtype; int h_length; char **h_addr_list; };
#define h_addr h_addr_list[0]
struct linger { int l_onoff, l_linger; };
#define SO_BROADCAST 0x20
#define SO_LINGER 0x80
#define SO_SNDBUF 0x1001
#define SO_RCVBUF 0x1002
#define SO_KEEPALIVE 8
#define IPPROTO_UDP 17
#define IPPROTO_IP 0
#define INADDR_BROADCAST 0xffffffffu
#define INADDR_NONE 0xffffffffu
#define INADDR_LOOPBACK 0x7f000001u
#define MSG_PEEK 2
#define SOMAXCONN 5
#define INVALID_SOCKET_STUB (-1)
int recvfrom(int, void*, size_t, int, struct sockaddr*, socklen_t*);
int sendto(int, const void*, size_t, int, const struct sockaddr*, socklen_t);
int getpeername(int, struct sockaddr*, socklen_t*);
struct hostent *gethostbyname(const char*); struct hostent *gethostbyaddr(const void*, socklen_t, int);
int gethostname(char*, size_t);
uint32_t inet_addr(const char*); char *inet_ntoa(struct in_addr); int inet_aton(const char*, struct in_addr*);
#ifdef __cplusplus
}
#endif
#include <sys/select.h>
