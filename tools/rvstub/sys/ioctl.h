#pragma once
#define FIONBIO 1
#define FIONREAD 2
#define SIOCGIFCONF 3
#define SIOCGIFADDR 4
#define SIOCGIFFLAGS 5
#ifdef __cplusplus
extern "C"
#endif
int ioctl(int, unsigned long, ...);
