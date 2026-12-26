// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// No network in this build: networking/networking.cpp and
// Descent3/mission_download.cpp are out, the engine's calls end here.
// Every call says that there was nothing to receive or to send.
#include <filesystem>

#include "crossplat.h"
#include "pstypes.h"
#include "networking.h"
#include "mission_download.h"
#include "osiris_vector.h"

BOOL TCP_active = FALSE;
BOOL IPX_active = FALSE;
uint16_t nw_ListenPort = 0;
msn_urls Net_msn_URLs;

int make_nonblocking(SOCKET) { return -1; }
void nw_CloseSocket(SOCKET *) {}
void nw_InitSockets(uint16_t) {}
void nw_InitNetworking(int) {}
uint32_t nw_GetThisIP() { return 0; }
int nw_CheckListenSocket(network_address *) { return -1; }
int nw_CheckReliableSocket(int) { return 0; }
void nw_ConnectToServer(SOCKET *socket, network_address *) { *socket = INVALID_SOCKET; }
void nw_GetMyAddress(network_address *addr) { *addr = network_address{}; }
void msn_DoAskForURL(uint8_t *, network_address *) {}
uint32_t nw_GetHostAddressFromNumbers(char *) { return 0; }
void nw_GetNumbersFromHostAddress(network_address *, char *str) { *str = 0; }
int nw_Send(network_address *, void *, int, int) { return 0; }
int nw_Receive(void *, network_address *) { return 0; }
int nw_SendReliable(uint32_t, uint8_t *, int, bool) { return -1; }
int nw_ReceiveReliable(SOCKET, uint8_t *, int) { return 0; }
int nw_Asyncgethostbyname(uint32_t *, int, char *) { return -1; }
int nw_ReccomendPPS() { return 0; }
void nw_DoNetworkIdle() {}
int nw_RegisterCallback(NetworkReceiveCallback, uint8_t) { return 0; }
NetworkReceiveCallback nw_UnRegisterCallback(uint8_t) { return nullptr; }
int nw_SendWithID(uint8_t, uint8_t *, int, network_address *) { return 0; }
int nw_DoReceiveCallbacks() { return 0; }
void msn_DoCurrMsnURLs(uint8_t *, network_address *) {}
int msn_CheckGetMission(network_address *, const char *) { return 0; }
int CheckGetD3M(char *) { return 0; }

// The one function of scripts/osiris_vector.cpp that the engine's vecmat
// has not under the same name.
scalar vm_VectorNormalize(vector *a) {
  scalar mag = a->mag();
  if (mag > 0)
    *a /= mag;
  else {
    *a = vector::id(0);
    mag = 0.0f;
  }
  return mag;
}

#ifdef __riscv
// Sockets, for the parts of the engine that open one themselves (dedicated
// server, GameSpy): none can be made.
#include <pwd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
extern "C" {
int socket(int, int, int) { return -1; }
int accept(int, struct sockaddr *, socklen_t *) { return -1; }
int bind(int, const struct sockaddr *, socklen_t) { return -1; }
int listen(int, int) { return -1; }
int shutdown(int, int) { return -1; }
int recv(int, void *, size_t, int) { return -1; }
int recvfrom(int, void *, size_t, int, struct sockaddr *, socklen_t *) { return -1; }
int send(int, const void *, size_t, int) { return -1; }
int sendto(int, const void *, size_t, int, const struct sockaddr *, socklen_t) { return -1; }
struct hostent *gethostbyname(const char *) { return nullptr; }
uint32_t inet_addr(const char *) { return 0; }
char *inet_ntoa(struct in_addr) {
  static char none[] = "0.0.0.0";
  return none;
}
uid_t geteuid(void) { return 0; }
struct passwd *getpwuid(uid_t) { return nullptr; }
}
#endif
