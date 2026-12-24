#ifndef MINI_WINSOCK2_H
#define MINI_WINSOCK2_H

#include <windows.h>

typedef UINT_PTR SOCKET;
typedef unsigned long u_long;
typedef struct IUnknown IUnknown;
#define INVALID_SOCKET  (SOCKET)(~0)
#define SOCKET_ERROR    (-1)

#define AF_INET         2
#define SOCK_STREAM     1
#define SOCK_DGRAM      2
#define IPPROTO_TCP     6
#define IPPROTO_UDP     17

#define SOL_SOCKET      0xffff
#define SO_REUSEADDR    0x0004
#define SO_BROADCAST    0x0020
#define SO_SNDBUF       0x1001
#define SO_RCVBUF       0x1002
#define SO_RCVTIMEO     0x1006
#define SO_ERROR        0x1007
#define TCP_NODELAY     0x0001

#define INADDR_ANY       0x00000000u
#define INADDR_BROADCAST 0xffffffffu
#define INADDR_NONE      0xffffffffu

#define FIONBIO         0x8004667eu
#ifndef WSAEWOULDBLOCK
#define WSAEWOULDBLOCK  10035
#endif

#define SIO_GET_INTERFACE_LIST 0x4004747Fu
#define IFF_UP          0x00000001
#define IFF_BROADCAST   0x00000002
#define IFF_LOOPBACK    0x00000004

#define WSADESCRIPTION_LEN 256
#define WSASYS_STATUS_LEN  128

typedef struct WSAData {
    WORD wVersion;
    WORD wHighVersion;
    char szDescription[WSADESCRIPTION_LEN + 1];
    char szSystemStatus[WSASYS_STATUS_LEN + 1];
    unsigned short iMaxSockets;
    unsigned short iMaxUdpDg;
    char *lpVendorInfo;
} WSADATA, *LPWSADATA;

struct in_addr {
    union {
        struct { BYTE s_b1, s_b2, s_b3, s_b4; } S_un_b;
        struct { WORD s_w1, s_w2; } S_un_w;
        DWORD S_addr;
    } S_un;
#define s_addr S_un.S_addr
};

struct sockaddr {
    WORD sa_family;
    char sa_data[14];
};

struct sockaddr_in {
    short sin_family;
    WORD  sin_port;
    struct in_addr sin_addr;
    char  sin_zero[8];
};

typedef union sockaddr_gen {
    struct sockaddr Address;
    struct sockaddr_in AddressIn;
    char pad[24];
} sockaddr_gen;

typedef struct _INTERFACE_INFO {
    ULONG iiFlags;
    sockaddr_gen iiAddress;
    sockaddr_gen iiBroadcastAddress;
    sockaddr_gen iiNetmask;
} INTERFACE_INFO;

struct hostent {
    char  *h_name;
    char **h_aliases;
    short  h_addrtype;
    short  h_length;
    char **h_addr_list;
};

struct timeval {
    long tv_sec;
    long tv_usec;
};

#define FD_SETSIZE 64
typedef struct fd_set {
    unsigned int fd_count;
    SOCKET fd_array[FD_SETSIZE];
} fd_set;

#define FD_ZERO(set) (((fd_set *)(set))->fd_count = 0)
#define FD_SET(fd, set) do { \
    unsigned int __i; \
    for (__i = 0; __i < ((fd_set *)(set))->fd_count; __i++) { \
        if (((fd_set *)(set))->fd_array[__i] == (fd)) break; \
    } \
    if (__i == ((fd_set *)(set))->fd_count && ((fd_set *)(set))->fd_count < FD_SETSIZE) { \
        ((fd_set *)(set))->fd_array[__i] = (fd); \
        ((fd_set *)(set))->fd_count++; \
    } \
} while(0)

static int __fd_isset_helper(SOCKET fd, const fd_set *set) {
    unsigned int i;
    for (i = 0; i < set->fd_count; i++) {
        if (set->fd_array[i] == fd) return 1;
    }
    return 0;
}
#define FD_ISSET(fd, set) __fd_isset_helper((fd), (const fd_set *)(set))

int WINAPI WSAStartup(WORD wVersionRequested, LPWSADATA lpWSAData);
int WINAPI WSACleanup(void);
int WINAPI WSAGetLastError(void);
SOCKET WINAPI socket(int af, int type, int protocol);
int WINAPI closesocket(SOCKET s);
int WINAPI bind(SOCKET s, const struct sockaddr *name, int namelen);
int WINAPI listen(SOCKET s, int backlog);
SOCKET WINAPI accept(SOCKET s, struct sockaddr *addr, int *addrlen);
int WINAPI connect(SOCKET s, const struct sockaddr *name, int namelen);
int WINAPI send(SOCKET s, const char *buf, int len, int flags);
int WINAPI recv(SOCKET s, char *buf, int len, int flags);
int WINAPI sendto(SOCKET s, const char *buf, int len, int flags, const struct sockaddr *to, int tolen);
int WINAPI recvfrom(SOCKET s, char *buf, int len, int flags, struct sockaddr *from, int *fromlen);
int WINAPI setsockopt(SOCKET s, int level, int optname, const char *optval, int optlen);
int WINAPI getsockopt(SOCKET s, int level, int optname, char *optval, int *optlen);
int WINAPI ioctlsocket(SOCKET s, long cmd, u_long *argp);
int WINAPI select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, const struct timeval *timeout);
int WINAPI WSAIoctl(SOCKET s, DWORD dwIoControlCode, LPVOID lpvInBuffer, DWORD cbInBuffer, LPVOID lpvOutBuffer, DWORD cbOutBuffer, LPDWORD lpcbBytesReturned, LPVOID lpOverlapped, LPVOID lpCompletionRoutine);
unsigned long WINAPI inet_addr(const char *cp);
char * WINAPI inet_ntoa(struct in_addr in);
struct hostent * WINAPI gethostbyname(const char *name);
WORD WINAPI htons(WORD hostshort);
WORD WINAPI ntohs(WORD netshort);
DWORD WINAPI htonl(DWORD hostlong);
DWORD WINAPI ntohl(DWORD netlong);

#endif
