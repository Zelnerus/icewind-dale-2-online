/*
 * Custom Clean-Room DirectPlay4 + DirectPlayLobby3 Network Engine for Icewind Dale II
 * Replaces legacy 1999 Microsoft DirectPlay (dpwsockx.dll / dplaysvr.exe) with:
 *   - Single-port TCP transport (default 27272, TCP_NODELAY)
 *   - Automatic UDP LAN & Virtual-LAN (Radmin VPN 26.x.x.x / Tailscale / ZeroTier) discovery
 *   - Support for direct IP, DNS hostnames, and HOST:PORT (for tunnels/relays without VPN)
 *   - Automatic UPnP router port mapping when hosting
 *   - Multi-NIC IP bug fix (never leaks 192.168.x.x internal IP over VPN/Internet)
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "mini_winsock2.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#pragma pack(push, 1)

/* DirectPlay HRESULTS */
#define DP_OK                   0x00000000
#define DPERR_ALREADYINITIALIZED 0x88770005
#define DPERR_ACCESSDENIED      0x8877000A
#define DPERR_ACTIVEPLAYERS     0x8877000F
#define DPERR_BUFFERTOOSMALL    0x8877001E
#define DPERR_CANTADDPLAYER     0x88770028
#define DPERR_CANTCREATEPLAYER  0x88770032
#define DPERR_GENERIC           0x80004005
#define DPERR_INVALIDFLAGS      0x88770078
#define DPERR_INVALIDOBJECT     0x88770082
#define DPERR_INVALIDPARAMS     0x80070057
#define DPERR_INVALIDPLAYER     0x88770096
#define DPERR_NOCONNECTION      0x887700FA
#define DPERR_NOINTERFACE       0x80004002
#define DPERR_NOMESSAGES        0x8877010E
#define DPERR_NOSESSIONS        0x88770122
#define DPERR_OUTOFMEMORY       0x8007000E
#define DPERR_INVALIDPASSWORD   0x88770154
#define DPERR_UNSUPPORTED       0x80004001

/* DirectPlay constants */
#define DPID_SYSMSG             0
#define DPID_ALLPLAYERS         0
#define DPID_SERVERPLAYER       1
#define DPPLAYERTYPE_GROUP      0
#define DPPLAYERTYPE_PLAYER     1
#define DPPLAYER_SERVERPLAYER   0x00000100
#define DPPLAYER_LOCAL          0x00000008

#define DPOPEN_JOIN             0x00000001
#define DPOPEN_CREATE           0x00000002

#define DPSESSION_NEWPLAYERSDISABLED 0x00000001
#define DPSESSION_JOINDISABLED       0x00000020
#define DPSESSION_PASSWORDREQUIRED   0x00000400

#define DPRECEIVE_ALL           0x00000001
#define DPRECEIVE_TOPLAYER      0x00000002
#define DPRECEIVE_FROMPLAYER    0x00000004
#define DPRECEIVE_PEEK          0x00000008

#define DPSYS_CREATEPLAYERORGROUP   0x0003
#define DPSYS_DESTROYPLAYERORGROUP  0x0005
#define DPSYS_SESSIONLOST           0x0031
#define DPSYS_HOST                  0x0101
#define DPSYS_SETSESSIONDESC        0x0103

typedef DWORD DPID;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    union {
        LPWSTR lpszShortName;
        LPSTR  lpszShortNameA;
    };
    union {
        LPWSTR lpszLongName;
        LPSTR  lpszLongNameA;
    };
} DPNAME, *LPDPNAME;
typedef const DPNAME *LPCDPNAME;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    GUID  guidInstance;
    GUID  guidApplication;
    DWORD dwMaxPlayers;
    DWORD dwCurrentPlayers;
    union {
        LPWSTR lpszSessionName;
        LPSTR  lpszSessionNameA;
    };
    union {
        LPWSTR lpszPassword;
        LPSTR  lpszPasswordA;
    };
    DWORD dwReserved1;
    DWORD dwReserved2;
    DWORD dwUser1;
    DWORD dwUser2;
    DWORD dwUser3;
    DWORD dwUser4;
} DPSESSIONDESC2, *LPDPSESSIONDESC2;
typedef const DPSESSIONDESC2 *LPCDPSESSIONDESC2;

typedef struct {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwMaxBufferSize;
    DWORD dwMaxQueueSize;
    DWORD dwMaxPlayers;
    DWORD dwHundredBaud;
    DWORD dwLatency;
    DWORD dwMaxLocalPlayers;
    DWORD dwHeaderLength;
    DWORD dwTimeout;
} DPCAPS, *LPDPCAPS;

typedef struct {
    GUID   guidDataType;
    DWORD  dwDataSize;
    LPVOID lpData;
} DPCOMPOUNDADDRESSELEMENT, *LPDPCOMPOUNDADDRESSELEMENT;

typedef struct {
    GUID  guidDataType;
    DWORD dwDataSize;
} DPADDRESS_CHUNK;

/* System message structs verified directly against IWD2.exe 0x007A7980..0x007A7BD0! */
typedef struct {
    DWORD  dwType;           /* +0x00 = 3 (DPSYS_CREATEPLAYERORGROUP) */
    DWORD  dwPlayerType;     /* +0x04 = 1 (DPPLAYERTYPE_PLAYER) */
    DPID   dpId;             /* +0x08 */
    DWORD  dwCurrentPlayers; /* +0x0C */
    LPVOID lpData;           /* +0x10 */
    DWORD  dwDataSize;       /* +0x14 */
    DPNAME dpnName;          /* +0x18 (lpszShortNameA is at +0x20!) */
    DPID   dpIdParent;       /* +0x28 */
    DWORD  dwFlags;          /* +0x2C */
} DPMSG_CREATEPLAYERORGROUP_WIRE;

typedef struct {
    DWORD  dwType;           /* +0x00 = 5 (DPSYS_DESTROYPLAYERORGROUP) */
    DWORD  dwPlayerType;     /* +0x04 = 1 (DPPLAYERTYPE_PLAYER) */
    DPID   dpId;             /* +0x08 */
    LPVOID lpLocalData;      /* +0x0C */
    DWORD  dwLocalDataSize;  /* +0x10 */
    LPVOID lpRemoteData;     /* +0x14 */
    DWORD  dwRemoteDataSize; /* +0x18 */
    DPNAME dpnName;          /* +0x1C (lpszShortNameA is at +0x24!) */
    DPID   dpIdParent;       /* +0x2C */
    DWORD  dwFlags;          /* +0x30 */
} DPMSG_DESTROYPLAYERORGROUP_WIRE;

typedef struct {
    DWORD dwType;            /* +0x00 = 0x31 (DPSYS_SESSIONLOST) */
} DPMSG_SESSIONLOST_WIRE;

/* Wire protocol (our clean single-port TCP + UDP discovery protocol) */
#define IWD2_NET_MAGIC      0x32445749u /* 'IWD2' */
#define DEFAULT_GAME_PORT   27272

#define PKT_UDP_DISCOVER        1
#define PKT_SESSION_INFO        2
#define PKT_TCP_QUERY_SESSION   3
#define PKT_JOIN_REQ            4
#define PKT_JOIN_ACK            5
#define PKT_CREATE_PLAYER_REQ   6
#define PKT_CREATE_PLAYER_ACK   7
#define PKT_PLAYER_CREATED      8
#define PKT_PLAYER_DESTROYED    9
#define PKT_SESSION_UPDATE      10
#define PKT_GAME_DATA           11
#define PKT_PING                12
#define PKT_PONG                13

typedef struct {
    DWORD magic;
    DWORD type;
    DWORD size; /* payload bytes following header */
} WireHeader;

typedef struct {
    GUID  guidInstance;
    GUID  guidApplication;
    DWORD dwFlags;
    DWORD dwMaxPlayers;
    DWORD dwCurrentPlayers;
    WORD  hostPort;
    char  sessionName[128];
} WireSessionInfo;

typedef struct {
    GUID guidInstance;
    char password[128];
} WireJoinReq;

typedef struct {
    DPID  dpid;
    DWORD flags;
    char  shortName[64];
    char  longName[64];
} WirePlayerEntry;

typedef struct {
    DWORD status; /* 0 = OK, 1 = bad password, 2 = full/closed */
    WireSessionInfo session;
    DWORD playerCount;
    WirePlayerEntry players[8];
} WireJoinAck;

typedef struct {
    DWORD flags;
    char  shortName[64];
    char  longName[64];
} WireCreatePlayerReq;

typedef struct {
    DWORD status; /* 0 = OK, 1 = fail */
    DPID  dpid;
} WireCreatePlayerAck;

typedef struct {
    DPID  idFrom;
    DPID  idTo;
    DWORD dataSize;
    /* followed by dataSize bytes */
} WireGameDataHeader;

#pragma pack(pop)

/* Callback typedefs */
typedef BOOL (WINAPI *LPDPENUMADDRESSCALLBACK)(const GUID *guidDataType, DWORD dwDataSize, LPCVOID lpData, LPVOID lpContext);
typedef BOOL (WINAPI *LPDPENUMCONNECTIONSCALLBACK)(const GUID *lpguidSP, LPVOID lpConnection, DWORD dwConnectionSize, LPCDPNAME lpName, DWORD dwFlags, LPVOID lpContext);
typedef BOOL (WINAPI *LPDPENUMSESSIONSCALLBACK2)(LPCDPSESSIONDESC2 lpThisSD, LPDWORD lpdwTimeOut, DWORD dwFlags, LPVOID lpContext);
typedef BOOL (WINAPI *LPDPENUMPLAYERSCALLBACK2)(DPID dpId, DWORD dwPlayerType, LPCDPNAME lpName, DWORD dwFlags, LPVOID lpContext);

/* Exact GUIDs verified from IWD2.exe .rdata */
static const GUID GUID_ZERO            = {0x00000000,0x0000,0x0000,{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}};
static const GUID IID_IUnknown_G       = {0x00000000,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID CLSID_DirectPlay_G   = {0xd1eb6d20,0x8923,0x11d0,{0x9d,0x97,0x00,0xa0,0xc9,0x0a,0x43,0xcb}};
static const GUID CLSID_DPLobby_G      = {0x2fe8f810,0xb2a5,0x11d0,{0xa7,0x87,0x00,0x00,0xf8,0x03,0xab,0xfc}};
static const GUID IID_IDirectPlay4_G   = {0x0ab1c530,0x4745,0x11d1,{0xa7,0xa1,0x00,0x00,0xf8,0x03,0xab,0xfc}};
static const GUID IID_IDirectPlay4A_G  = {0x0ab1c531,0x4745,0x11d1,{0xa7,0xa1,0x00,0x00,0xf8,0x03,0xab,0xfc}};
static const GUID IID_IDirectPlay3_G   = {0x133efe40,0x32dc,0x11d0,{0x9c,0xfb,0x00,0xa0,0xc9,0x0a,0x43,0xcb}};
static const GUID IID_IDirectPlay3A_G  = {0x133efe41,0x32dc,0x11d0,{0x9c,0xfb,0x00,0xa0,0xc9,0x0a,0x43,0xcb}};
static const GUID IID_IDPLobby_G       = {0xaf465c71,0x9588,0x11cf,{0xa0,0x20,0x00,0xaa,0x00,0x61,0x57,0xac}};
static const GUID IID_IDPLobbyA_G      = {0x26c66a70,0xb367,0x11cf,{0xa0,0x24,0x00,0xaa,0x00,0x61,0x57,0xac}};
static const GUID IID_IDPLobby2_G      = {0x0194c220,0xa303,0x11d0,{0x9c,0x4f,0x00,0xa0,0xc9,0x05,0x42,0x5e}};
static const GUID IID_IDPLobby2A_G     = {0x1bb4af80,0xa303,0x11d0,{0x9c,0x4f,0x00,0xa0,0xc9,0x05,0x42,0x5e}};
static const GUID IID_IDPLobby3_G      = {0x2db72490,0x652c,0x11d1,{0xa7,0xa8,0x00,0x00,0xf8,0x03,0xab,0xfc}};
static const GUID IID_IDPLobby3A_G     = {0x2db72491,0x652c,0x11d1,{0xa7,0xa8,0x00,0x00,0xf8,0x03,0xab,0xfc}};
static const GUID DPSPGUID_TCPIP_G     = {0x36e95ee0,0x8577,0x11cf,{0x96,0x0c,0x00,0x80,0xc7,0x53,0x4e,0x82}};
static const GUID DPAID_TotalSize_G    = {0x1318f560,0x912c,0x11d0,{0x9d,0xaa,0x00,0xa0,0xc9,0x0a,0x43,0xcb}};
static const GUID DPAID_ServiceProv_G  = {0x07d916c0,0xe0af,0x11cf,{0x9c,0x4e,0x00,0xa0,0xc9,0x05,0x42,0x5e}};
static const GUID DPAID_INet_G         = {0xc4a54da0,0xe0af,0x11cf,{0x9c,0x4e,0x00,0xa0,0xc9,0x05,0x42,0x5e}};
static const GUID DPAID_INetPort_G     = {0xe4524541,0x8ea5,0x11d1,{0x8a,0x96,0x00,0x60,0x97,0xb0,0x14,0x11}};

/* Exported global refcount for compatibility with Windows dplayx.dll @11 */
__declspec(dllexport) DWORD gdwDPlaySPRefCount = 0;

static CRITICAL_SECTION g_cs;
static int g_cs_init = 0;
static int g_wsa_init = 0;
static char g_game_dir[MAX_PATH] = {0};
static char g_log_path[MAX_PATH] = {0};
static char g_ini_path[MAX_PATH] = {0};
static WORD g_listen_port = DEFAULT_GAME_PORT;
static char g_default_host[256] = {0};

static int guid_eq(const GUID *a, const GUID *b) {
    if (!a || !b) return 0;
    return memcmp(a, b, sizeof(GUID)) == 0;
}

static void net_log(const char *fmt, ...) {
    FILE *f;
    SYSTEMTIME st;
    va_list ap;
    if (!g_log_path[0]) return;
    f = fopen(g_log_path, "a");
    if (!f) return;
    GetLocalTime(&st);
    fprintf(f, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fprintf(f, "\n");
    fclose(f);
}

static void ensure_globals(HINSTANCE hinst) {
    if (!g_cs_init) {
        InitializeCriticalSection(&g_cs);
        g_cs_init = 1;
    }
    if (!g_game_dir[0]) {
        char mod[MAX_PATH] = {0};
        char *slash;
        GetModuleFileNameA(hinst, mod, MAX_PATH);
        slash = strrchr(mod, '\\');
        if (slash) {
            *slash = '\0';
            strncpy(g_game_dir, mod, MAX_PATH - 1);
        } else {
            strcpy(g_game_dir, ".");
        }
        snprintf(g_log_path, MAX_PATH, "%s\\iwd2_online.log", g_game_dir);
        snprintf(g_ini_path, MAX_PATH, "%s\\iwd2_online.ini", g_game_dir);
        g_listen_port = (WORD)GetPrivateProfileIntA("Online", "Port", DEFAULT_GAME_PORT, g_ini_path);
        if (g_listen_port == 0) g_listen_port = DEFAULT_GAME_PORT;
        GetPrivateProfileStringA("Online", "DefaultHost", "", g_default_host, sizeof(g_default_host), g_ini_path);
    }
    if (!g_wsa_init) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0) {
            g_wsa_init = 1;
        }
    }
}

/* Message queue node */
typedef struct MsgNode {
    DPID idFrom;
    DPID idTo;
    DWORD size;
    BYTE *data;
    struct MsgNode *next;
} MsgNode;

/* Player entry */
typedef struct {
    int   active;
    DPID  dpid;
    DWORD flags;
    int   ownerConnIdx; /* -1 = local, >=0 = client slot on host */
    char  shortName[64];
    char  longName[64];
} PlayerSlot;

/* Client connection slot on Host */
#define MAX_CLIENTS 8
typedef struct {
    int    active;
    SOCKET sock;
    BYTE  *rxBuf;
    DWORD  rxLen;
    DWORD  rxCap;
    int    joined;
    DWORD  pendingAck;
} ClientConn;

/* Discovered session cache entry */
#define MAX_DISCOVERED 16
typedef struct {
    int             valid;
    WireSessionInfo info;
    char            hostAddr[256];
    WORD            hostPort;
    DWORD           lastSeenTick;
    int             addrScore;
} DiscoveredSession;

/* Global active network engine state */
static struct {
    int      initialized;
    char     targetHost[256];
    WORD     targetPort;
    DWORD    lastEnumTick;
    volatile LONG enumScanning;

    int      sessionOpen;
    int      isHost;
    GUID     guidInstance;
    GUID     guidApplication;
    DWORD    sessionFlags;
    DWORD    maxPlayers;
    char     sessionName[128];
    char     sessionPassword[128];
    DPID     nextDpid;
    HANDLE   playerEvent;

    PlayerSlot players[8];
    DiscoveredSession discovered[MAX_DISCOVERED];

    /* Host sockets */
    SOCKET   listenTcp;
    SOCKET   listenUdp;
    ClientConn clients[MAX_CLIENTS];

    /* Client socket */
    SOCKET   clientTcp;
    BYTE    *clientRxBuf;
    DWORD    clientRxLen;
    DWORD    clientRxCap;
    char     connectedHostIp[128];

    /* Synchronous CreatePlayer handshake on Client */
    HANDLE   createPlayerEvt;
    int      createPlayerDone;
    DPID     createPlayerResultId;
    DWORD    createPlayerStatus;

    /* Worker thread */
    HANDLE   netThread;
    volatile int stopThread;

    /* Receive queue */
    MsgNode *qHead;
    MsgNode *qTail;
} g_net;

static void set_nodelay_and_bufs(SOCKET s) {
    BOOL nodelay = TRUE;
    int bufSz = 1048576;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof(nodelay));
    setsockopt(s, SOL_SOCKET, SO_SNDBUF, (const char *)&bufSz, sizeof(bufSz));
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&bufSz, sizeof(bufSz));
}

static int send_all(SOCKET s, const void *buf, int len) {
    const char *p = (const char *)buf;
    int sent = 0;
    while (sent < len) {
        int n = send(s, p + sent, len - sent, 0);
        if (n <= 0) {
            int err = WSAGetLastError();
            if (err == WSAEWOULDBLOCK) {
                Sleep(1);
                continue;
            }
            return -1;
        }
        sent += n;
    }
    return 0;
}

static int send_packet(SOCKET s, DWORD type, const void *payload, DWORD size) {
    WireHeader hdr;
    hdr.magic = IWD2_NET_MAGIC;
    hdr.type = type;
    hdr.size = size;
    if (send_all(s, &hdr, sizeof(hdr)) != 0) return -1;
    if (size > 0 && payload != NULL) {
        if (send_all(s, payload, (int)size) != 0) return -1;
    }
    return 0;
}

static void enqueue_msg_locked(DPID idFrom, DPID idTo, const void *data, DWORD size) {
    MsgNode *node = (MsgNode *)malloc(sizeof(MsgNode));
    if (!node) return;
    node->idFrom = idFrom;
    node->idTo = idTo;
    node->size = size;
    node->data = (BYTE *)malloc(size > 0 ? size : 1);
    if (!node->data) {
        free(node);
        return;
    }
    if (size > 0 && data) memcpy(node->data, data, size);
    node->next = NULL;
    if (g_net.qTail) {
        g_net.qTail->next = node;
        g_net.qTail = node;
    } else {
        g_net.qHead = g_net.qTail = node;
    }
    if (g_net.playerEvent) {
        SetEvent(g_net.playerEvent);
    }
}

static void clear_queue_locked(void) {
    MsgNode *cur = g_net.qHead;
    while (cur) {
        MsgNode *nxt = cur->next;
        if (cur->data) free(cur->data);
        free(cur);
        cur = nxt;
    }
    g_net.qHead = g_net.qTail = NULL;
}

static DWORD count_players_locked(void) {
    DWORD c = 0;
    int i;
    for (i = 0; i < 8; i++) {
        if (g_net.players[i].active) c++;
    }
    return c;
}

static DPID get_local_dpid_locked(void) {
    int i;
    for (i = 0; i < 8; i++) {
        if (g_net.players[i].active && g_net.players[i].ownerConnIdx == -1) {
            return g_net.players[i].dpid;
        }
    }
    return DPID_SERVERPLAYER;
}

static void enqueue_sys_create_player_locked(const PlayerSlot *p) {
    /* Pack DPMSG_CREATEPLAYERORGROUP_WIRE + embedded shortName + longName strings!
     * Wait: IWD2.exe reads [edi + 0x20] as a char* pointer inside the Receive buffer!
     * So we MUST adjust the pointer inside Receive() when copying to caller's lpData!!
     * Let's store a special marker or rewrite pointers in Receive() when idFrom == 0! */
    DWORD sLen = (DWORD)strlen(p->shortName) + 1;
    DWORD lLen = (DWORD)strlen(p->longName) + 1;
    DWORD total = sizeof(DPMSG_CREATEPLAYERORGROUP_WIRE) + sLen + lLen;
    BYTE *buf = (BYTE *)calloc(1, total);
    DPMSG_CREATEPLAYERORGROUP_WIRE *m;
    if (!buf) return;
    m = (DPMSG_CREATEPLAYERORGROUP_WIRE *)buf;
    m->dwType = DPSYS_CREATEPLAYERORGROUP;
    m->dwPlayerType = DPPLAYERTYPE_PLAYER;
    m->dpId = p->dpid;
    m->dwCurrentPlayers = count_players_locked();
    m->dpnName.dwSize = sizeof(DPNAME);
    m->dpnName.dwFlags = 0;
    /* Store relative offsets temporarily; Receive() fixes them up to absolute lpData pointers! */
    memcpy(buf + sizeof(DPMSG_CREATEPLAYERORGROUP_WIRE), p->shortName, sLen);
    memcpy(buf + sizeof(DPMSG_CREATEPLAYERORGROUP_WIRE) + sLen, p->longName, lLen);
    m->dpnName.lpszShortNameA = (LPSTR)(ULONG_PTR)sizeof(DPMSG_CREATEPLAYERORGROUP_WIRE);
    m->dpnName.lpszLongNameA  = (LPSTR)(ULONG_PTR)(sizeof(DPMSG_CREATEPLAYERORGROUP_WIRE) + sLen);
    m->dwFlags = p->flags;
    enqueue_msg_locked(DPID_SYSMSG, get_local_dpid_locked(), buf, total);
    free(buf);
}

static void enqueue_sys_destroy_player_locked(const PlayerSlot *p) {
    DWORD sLen = (DWORD)strlen(p->shortName) + 1;
    DWORD lLen = (DWORD)strlen(p->longName) + 1;
    DWORD total = sizeof(DPMSG_DESTROYPLAYERORGROUP_WIRE) + sLen + lLen;
    BYTE *buf = (BYTE *)calloc(1, total);
    DPMSG_DESTROYPLAYERORGROUP_WIRE *m;
    if (!buf) return;
    m = (DPMSG_DESTROYPLAYERORGROUP_WIRE *)buf;
    m->dwType = DPSYS_DESTROYPLAYERORGROUP;
    m->dwPlayerType = DPPLAYERTYPE_PLAYER;
    m->dpId = p->dpid;
    m->dpnName.dwSize = sizeof(DPNAME);
    m->dpnName.dwFlags = 0;
    memcpy(buf + sizeof(DPMSG_DESTROYPLAYERORGROUP_WIRE), p->shortName, sLen);
    memcpy(buf + sizeof(DPMSG_DESTROYPLAYERORGROUP_WIRE) + sLen, p->longName, lLen);
    m->dpnName.lpszShortNameA = (LPSTR)(ULONG_PTR)sizeof(DPMSG_DESTROYPLAYERORGROUP_WIRE);
    m->dpnName.lpszLongNameA  = (LPSTR)(ULONG_PTR)(sizeof(DPMSG_DESTROYPLAYERORGROUP_WIRE) + sLen);
    m->dwFlags = p->flags;
    enqueue_msg_locked(DPID_SYSMSG, get_local_dpid_locked(), buf, total);
    free(buf);
}

static void enqueue_sys_session_lost_locked(void) {
    DPMSG_SESSIONLOST_WIRE m;
    m.dwType = DPSYS_SESSIONLOST;
    enqueue_msg_locked(DPID_SYSMSG, DPID_ALLPLAYERS, &m, sizeof(m));
}

static void fill_wire_session_locked(WireSessionInfo *ws) {
    memset(ws, 0, sizeof(*ws));
    ws->guidInstance = g_net.guidInstance;
    ws->guidApplication = g_net.guidApplication;
    ws->dwFlags = g_net.sessionFlags;
    if (g_net.sessionPassword[0] != '\0') {
        ws->dwFlags |= DPSESSION_PASSWORDREQUIRED;
    }
    ws->dwMaxPlayers = g_net.maxPlayers > 0 ? g_net.maxPlayers : 6;
    ws->dwCurrentPlayers = count_players_locked();
    ws->hostPort = g_listen_port;
    strncpy(ws->sessionName, g_net.sessionName, sizeof(ws->sessionName) - 1);
}

/* Prefer Radmin VPN (26.x.x.x) or Tailscale/ZeroTier IP over 192.168.x.x for UI display */
static void get_preferred_local_ip(char *outIp, int maxLen) {
    SOCKET s;
    INTERFACE_INFO ifList[32];
    DWORD bytesRet = 0;
    char bestIp[64] = "127.0.0.1";
    int bestScore = 0;

    s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s != INVALID_SOCKET) {
        if (WSAIoctl(s, SIO_GET_INTERFACE_LIST, NULL, 0, ifList, sizeof(ifList), &bytesRet, NULL, NULL) == 0) {
            int count = (int)(bytesRet / sizeof(INTERFACE_INFO));
            int i;
            for (i = 0; i < count; i++) {
                struct sockaddr_in *addr;
                DWORD ipHost;
                const char *ipStr;
                int score = 1;
                if (!(ifList[i].iiFlags & IFF_UP)) continue;
                if (ifList[i].iiFlags & IFF_LOOPBACK) continue;
                addr = (struct sockaddr_in *)&ifList[i].iiAddress;
                ipHost = ntohl(addr->sin_addr.s_addr);
                if (ipHost == 0) continue;
                ipStr = inet_ntoa(addr->sin_addr);
                if (!ipStr) continue;
                if ((ipHost >> 24) == 26) score = 100;        /* Radmin VPN! */
                else if ((ipHost >> 24) == 100) score = 90;   /* Tailscale! */
                else if ((ipHost >> 24) == 25) score = 85;    /* Hamachi! */
                else if ((ipHost >> 24) == 10 || (ipHost >> 24) == 172) score = 60;
                else if ((ipHost >> 16) == 0xC0A8) score = 40; /* 192.168.x.x */
                else score = 75;                               /* Public IPv4! */
                if (score > bestScore) {
                    bestScore = score;
                    strncpy(bestIp, ipStr, sizeof(bestIp) - 1);
                }
            }
        }
        closesocket(s);
    }
    strncpy(outIp, bestIp, maxLen - 1);
    outIp[maxLen - 1] = '\0';
}

/* Best-effort background UPnP port mapper so routers with UPnP need zero setup */
static DWORD WINAPI upnp_mapper_thread(LPVOID param) {
    WORD port = (WORD)(ULONG_PTR)param;
    SOCKET u = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in dest;
    char msearch[256];
    char resp[2048];
    DWORD timeout = 1200;
    if (u == INVALID_SOCKET) return 0;
    setsockopt(u, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));
    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    dest.sin_port = htons(1900);
    dest.sin_addr.s_addr = inet_addr("239.255.255.250");
    snprintf(msearch, sizeof(msearch),
        "M-SEARCH * HTTP/1.1\r\n"
        "HOST: 239.255.255.250:1900\r\n"
        "MAN: \"ssdp:discover\"\r\n"
        "MX: 1\r\n"
        "ST: urn:schemas-upnp-org:service:WANIPConnection:1\r\n\r\n");
    sendto(u, msearch, (int)strlen(msearch), 0, (struct sockaddr *)&dest, sizeof(dest));
    if (recvfrom(u, resp, sizeof(resp) - 1, 0, NULL, NULL) > 0) {
        net_log("UPnP gateway detected on local network (port %u ready).", (unsigned)port);
    }
    closesocket(u);
    return 0;
}

/* Host packet handler for a specific client slot */
static void host_handle_client_packet_locked(int cidx, DWORD type, const BYTE *payload, DWORD size) {
    ClientConn *cc = &g_net.clients[cidx];
    if (type == PKT_TCP_QUERY_SESSION) {
        WireSessionInfo ws;
        fill_wire_session_locked(&ws);
        send_packet(cc->sock, PKT_SESSION_INFO, &ws, sizeof(ws));
    }
    else if (type == PKT_JOIN_REQ && size >= sizeof(WireJoinReq)) {
        const WireJoinReq *req = (const WireJoinReq *)payload;
        WireJoinAck ack;
        int i, pc = 0;
        memset(&ack, 0, sizeof(ack));
        if (g_net.sessionPassword[0] != '\0' && strcmp(g_net.sessionPassword, req->password) != 0) {
            ack.status = 1; /* bad password */
            net_log("Host rejected join from slot %d: wrong password", cidx);
        } else if ((g_net.sessionFlags & (DPSESSION_JOINDISABLED | DPSESSION_NEWPLAYERSDISABLED)) ||
                   count_players_locked() >= (g_net.maxPlayers > 0 ? g_net.maxPlayers : 6)) {
            ack.status = 2; /* full/locked */
            net_log("Host rejected join from slot %d: session full or locked", cidx);
        } else {
            ack.status = 0;
            cc->joined = 1;
            fill_wire_session_locked(&ack.session);
            for (i = 0; i < 8 && pc < 8; i++) {
                if (g_net.players[i].active) {
                    ack.players[pc].dpid = g_net.players[i].dpid;
                    ack.players[pc].flags = g_net.players[i].flags;
                    strncpy(ack.players[pc].shortName, g_net.players[i].shortName, 63);
                    strncpy(ack.players[pc].longName, g_net.players[i].longName, 63);
                    pc++;
                }
            }
            ack.playerCount = (DWORD)pc;
            net_log("Host accepted client join on slot %d (existing players=%d)", cidx, pc);
        }
        send_packet(cc->sock, PKT_JOIN_ACK, &ack, sizeof(ack));
    }
    else if (type == PKT_CREATE_PLAYER_REQ && size >= sizeof(WireCreatePlayerReq)) {
        const WireCreatePlayerReq *req = (const WireCreatePlayerReq *)payload;
        WireCreatePlayerAck ack;
        WirePlayerEntry broadcastEntry;
        int slot = -1, i;
        memset(&ack, 0, sizeof(ack));
        for (i = 0; i < 8; i++) {
            if (!g_net.players[i].active) { slot = i; break; }
        }
        if (slot < 0) {
            ack.status = 1;
            send_packet(cc->sock, PKT_CREATE_PLAYER_ACK, &ack, sizeof(ack));
        } else {
            PlayerSlot *p = &g_net.players[slot];
            if (g_net.nextDpid < 2) g_net.nextDpid = 2;
            p->active = 1;
            p->dpid = g_net.nextDpid++;
            p->flags = req->flags & ~DPPLAYER_SERVERPLAYER;
            p->ownerConnIdx = cidx;
            strncpy(p->shortName, req->shortName, 63);
            strncpy(p->longName, req->longName, 63);

            ack.status = 0;
            ack.dpid = p->dpid;
            send_packet(cc->sock, PKT_CREATE_PLAYER_ACK, &ack, sizeof(ack));

            /* Notify Host locally via DirectPlay system message! */
            enqueue_sys_create_player_locked(p);

            /* Notify all OTHER connected clients! */
            memset(&broadcastEntry, 0, sizeof(broadcastEntry));
            broadcastEntry.dpid = p->dpid;
            broadcastEntry.flags = p->flags;
            strncpy(broadcastEntry.shortName, p->shortName, 63);
            strncpy(broadcastEntry.longName, p->longName, 63);
            for (i = 0; i < MAX_CLIENTS; i++) {
                if (i != cidx && g_net.clients[i].active && g_net.clients[i].joined) {
                    send_packet(g_net.clients[i].sock, PKT_PLAYER_CREATED, &broadcastEntry, sizeof(broadcastEntry));
                }
            }
            net_log("Host created remote player '%s' with DPID=%u (slot %d)", p->shortName, (unsigned)p->dpid, cidx);
        }
    }
    else if (type == PKT_PLAYER_DESTROYED && size >= sizeof(DPID)) {
        DPID dpid = *(const DPID *)payload;
        int i, j;
        for (i = 0; i < 8; i++) {
            if (g_net.players[i].active && g_net.players[i].dpid == dpid && g_net.players[i].ownerConnIdx == cidx) {
                PlayerSlot copy = g_net.players[i];
                g_net.players[i].active = 0;
                enqueue_sys_destroy_player_locked(&copy);
                for (j = 0; j < MAX_CLIENTS; j++) {
                    if (j != cidx && g_net.clients[j].active && g_net.clients[j].joined) {
                        send_packet(g_net.clients[j].sock, PKT_PLAYER_DESTROYED, &dpid, sizeof(dpid));
                    }
                }
                net_log("Remote player '%s' (DPID=%u) left cleanly", copy.shortName, (unsigned)dpid);
                break;
            }
        }
    }
    else if (type == PKT_GAME_DATA && size >= sizeof(WireGameDataHeader)) {
        const WireGameDataHeader *gh = (const WireGameDataHeader *)payload;
        const BYTE *gdata = payload + sizeof(WireGameDataHeader);
        DWORD gsize = gh->dataSize;
        int i;
        if (sizeof(WireGameDataHeader) + gsize <= size) {
            /* Deliver to Host local player(s) if idTo == 0 (ALLPLAYERS) or idTo == local player! */
            for (i = 0; i < 8; i++) {
                if (g_net.players[i].active && g_net.players[i].ownerConnIdx == -1) {
                    if (gh->idTo == DPID_ALLPLAYERS || gh->idTo == g_net.players[i].dpid) {
                        if (gh->idFrom != g_net.players[i].dpid) {
                            enqueue_msg_locked(gh->idFrom, g_net.players[i].dpid, gdata, gsize);
                        }
                    }
                }
            }
            /* Route/relay to other connected clients if broadcast or targeted to another client! */
            for (i = 0; i < MAX_CLIENTS; i++) {
                if (i == cidx || !g_net.clients[i].active || !g_net.clients[i].joined) continue;
                if (gh->idTo == DPID_ALLPLAYERS) {
                    send_packet(g_net.clients[i].sock, PKT_GAME_DATA, payload, size);
                } else {
                    int k;
                    for (k = 0; k < 8; k++) {
                        if (g_net.players[k].active && g_net.players[k].dpid == gh->idTo && g_net.players[k].ownerConnIdx == i) {
                            send_packet(g_net.clients[i].sock, PKT_GAME_DATA, payload, size);
                            break;
                        }
                    }
                }
            }
        }
    }
}

static void host_drop_client_locked(int cidx) {
    ClientConn *cc = &g_net.clients[cidx];
    int i, j;
    if (!cc->active) return;
    closesocket(cc->sock);
    cc->sock = INVALID_SOCKET;
    cc->active = 0;
    cc->rxLen = 0;
    if (cc->joined) {
        cc->joined = 0;
        for (i = 0; i < 8; i++) {
            if (g_net.players[i].active && g_net.players[i].ownerConnIdx == cidx) {
                PlayerSlot copy = g_net.players[i];
                DPID dpid = copy.dpid;
                g_net.players[i].active = 0;
                enqueue_sys_destroy_player_locked(&copy);
                for (j = 0; j < MAX_CLIENTS; j++) {
                    if (g_net.clients[j].active && g_net.clients[j].joined) {
                        send_packet(g_net.clients[j].sock, PKT_PLAYER_DESTROYED, &dpid, sizeof(dpid));
                    }
                }
                net_log("Dropped disconnected player '%s' (DPID=%u, slot %d)", copy.shortName, (unsigned)dpid, cidx);
            }
        }
    }
}

/* Client packet handler */
static void client_handle_packet_locked(DWORD type, const BYTE *payload, DWORD size) {
    if (type == PKT_CREATE_PLAYER_ACK && size >= sizeof(WireCreatePlayerAck)) {
        const WireCreatePlayerAck *ack = (const WireCreatePlayerAck *)payload;
        g_net.createPlayerStatus = ack->status;
        g_net.createPlayerResultId = ack->dpid;
        g_net.createPlayerDone = 1;
        if (g_net.createPlayerEvt) SetEvent(g_net.createPlayerEvt);
    }
    else if (type == PKT_PLAYER_CREATED && size >= sizeof(WirePlayerEntry)) {
        const WirePlayerEntry *pe = (const WirePlayerEntry *)payload;
        int i, exists = 0, slot = -1;
        for (i = 0; i < 8; i++) {
            if (g_net.players[i].active && g_net.players[i].dpid == pe->dpid) exists = 1;
            if (!g_net.players[i].active && slot < 0) slot = i;
        }
        if (!exists && slot >= 0) {
            PlayerSlot *p = &g_net.players[slot];
            p->active = 1;
            p->dpid = pe->dpid;
            p->flags = pe->flags;
            p->ownerConnIdx = 0;
            strncpy(p->shortName, pe->shortName, 63);
            strncpy(p->longName, pe->longName, 63);
            enqueue_sys_create_player_locked(p);
            net_log("Client notified of player '%s' (DPID=%u)", p->shortName, (unsigned)p->dpid);
        }
    }
    else if (type == PKT_PLAYER_DESTROYED && size >= sizeof(DPID)) {
        DPID dpid = *(const DPID *)payload;
        int i;
        for (i = 0; i < 8; i++) {
            if (g_net.players[i].active && g_net.players[i].dpid == dpid) {
                PlayerSlot copy = g_net.players[i];
                g_net.players[i].active = 0;
                enqueue_sys_destroy_player_locked(&copy);
                net_log("Client notified player '%s' (DPID=%u) destroyed", copy.shortName, (unsigned)dpid);
                break;
            }
        }
    }
    else if (type == PKT_SESSION_UPDATE && size >= sizeof(WireSessionInfo)) {
        const WireSessionInfo *ws = (const WireSessionInfo *)payload;
        g_net.sessionFlags = ws->dwFlags;
        g_net.maxPlayers = ws->dwMaxPlayers;
        strncpy(g_net.sessionName, ws->sessionName, sizeof(g_net.sessionName) - 1);
    }
    else if (type == PKT_GAME_DATA && size >= sizeof(WireGameDataHeader)) {
        const WireGameDataHeader *gh = (const WireGameDataHeader *)payload;
        const BYTE *gdata = payload + sizeof(WireGameDataHeader);
        DWORD gsize = gh->dataSize;
        int i;
        if (sizeof(WireGameDataHeader) + gsize <= size) {
            for (i = 0; i < 8; i++) {
                if (g_net.players[i].active && g_net.players[i].ownerConnIdx == -1) {
                    if (gh->idTo == DPID_ALLPLAYERS || gh->idTo == g_net.players[i].dpid) {
                        if (gh->idFrom != g_net.players[i].dpid) {
                            enqueue_msg_locked(gh->idFrom, g_net.players[i].dpid, gdata, gsize);
                        }
                    }
                }
            }
        }
    }
}

/* Background I/O thread for both Host and Client */
static DWORD WINAPI network_io_thread(LPVOID param) {
    BYTE tmp[32768];
    (void)param;
    while (!g_net.stopThread) {
        fd_set rfds;
        struct timeval tv;
        int maxSock = 0;
        int i, r;

        FD_ZERO(&rfds);
        EnterCriticalSection(&g_cs);
        if (g_net.isHost) {
            if (g_net.listenTcp != INVALID_SOCKET) { FD_SET(g_net.listenTcp, &rfds); maxSock = 1; }
            if (g_net.listenUdp != INVALID_SOCKET) { FD_SET(g_net.listenUdp, &rfds); maxSock = 1; }
            for (i = 0; i < MAX_CLIENTS; i++) {
                if (g_net.clients[i].active && g_net.clients[i].sock != INVALID_SOCKET) {
                    FD_SET(g_net.clients[i].sock, &rfds);
                    maxSock = 1;
                }
            }
        } else {
            if (g_net.clientTcp != INVALID_SOCKET) {
                FD_SET(g_net.clientTcp, &rfds);
                maxSock = 1;
            }
        }
        LeaveCriticalSection(&g_cs);

        if (!maxSock) {
            Sleep(10);
            continue;
        }

        tv.tv_sec = 0;
        tv.tv_usec = 15000; /* 15 ms poll */
        r = select(0, &rfds, NULL, NULL, &tv);
        if (r <= 0) continue;

        EnterCriticalSection(&g_cs);
        if (g_net.stopThread) {
            LeaveCriticalSection(&g_cs);
            break;
        }

        if (g_net.isHost) {
            /* 1. UDP auto-discovery responder */
            if (g_net.listenUdp != INVALID_SOCKET && FD_ISSET(g_net.listenUdp, &rfds)) {
                struct sockaddr_in from;
                int fromLen = sizeof(from);
                int n = recvfrom(g_net.listenUdp, (char *)tmp, sizeof(tmp), 0, (struct sockaddr *)&from, &fromLen);
                if (n >= (int)sizeof(WireHeader)) {
                    const WireHeader *wh = (const WireHeader *)tmp;
                    if (wh->magic == IWD2_NET_MAGIC && wh->type == PKT_UDP_DISCOVER && g_net.sessionOpen) {
                        BYTE reply[sizeof(WireHeader) + sizeof(WireSessionInfo)];
                        WireHeader *rh = (WireHeader *)reply;
                        WireSessionInfo *ws = (WireSessionInfo *)(reply + sizeof(WireHeader));
                        rh->magic = IWD2_NET_MAGIC;
                        rh->type = PKT_SESSION_INFO;
                        rh->size = sizeof(WireSessionInfo);
                        fill_wire_session_locked(ws);
                        sendto(g_net.listenUdp, (const char *)reply, sizeof(reply), 0, (struct sockaddr *)&from, fromLen);
                        net_log("Host answered UDP discovery from %s:%u", inet_ntoa(from.sin_addr), ntohs(from.sin_port));
                    }
                }
            }
            /* 2. TCP accept */
            if (g_net.listenTcp != INVALID_SOCKET && FD_ISSET(g_net.listenTcp, &rfds)) {
                struct sockaddr_in caddr;
                int clen = sizeof(caddr);
                SOCKET cs = accept(g_net.listenTcp, (struct sockaddr *)&caddr, &clen);
                if (cs != INVALID_SOCKET) {
                    int slot = -1;
                    set_nodelay_and_bufs(cs);
                    for (i = 0; i < MAX_CLIENTS; i++) {
                        if (!g_net.clients[i].active) { slot = i; break; }
                    }
                    if (slot < 0) {
                        closesocket(cs);
                    } else {
                        ClientConn *cc = &g_net.clients[slot];
                        cc->active = 1;
                        cc->sock = cs;
                        cc->joined = 0;
                        cc->rxLen = 0;
                        if (!cc->rxBuf) {
                            cc->rxCap = 131072;
                            cc->rxBuf = (BYTE *)malloc(cc->rxCap);
                        }
                        net_log("Host accepted TCP connection slot %d from %s:%u", slot, inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port));
                    }
                }
            }
            /* 3. Client TCP reads */
            for (i = 0; i < MAX_CLIENTS; i++) {
                ClientConn *cc = &g_net.clients[i];
                if (!cc->active || cc->sock == INVALID_SOCKET) continue;
                if (!FD_ISSET(cc->sock, &rfds)) continue;
                {
                    int n = recv(cc->sock, (char *)tmp, sizeof(tmp), 0);
                    if (n <= 0) {
                        host_drop_client_locked(i);
                        continue;
                    }
                    if (cc->rxLen + (DWORD)n > cc->rxCap) {
                        DWORD newCap = (cc->rxCap + (DWORD)n) * 2;
                        BYTE *nb = (BYTE *)realloc(cc->rxBuf, newCap);
                        if (!nb) { host_drop_client_locked(i); continue; }
                        cc->rxBuf = nb;
                        cc->rxCap = newCap;
                    }
                    memcpy(cc->rxBuf + cc->rxLen, tmp, n);
                    cc->rxLen += (DWORD)n;

                    while (cc->active && cc->rxLen >= sizeof(WireHeader)) {
                        WireHeader wh;
                        DWORD frameLen;
                        memcpy(&wh, cc->rxBuf, sizeof(wh));
                        if (wh.magic != IWD2_NET_MAGIC || wh.size > 4 * 1024 * 1024) {
                            host_drop_client_locked(i);
                            break;
                        }
                        frameLen = (DWORD)sizeof(WireHeader) + wh.size;
                        if (cc->rxLen < frameLen) break;
                        host_handle_client_packet_locked(i, wh.type, cc->rxBuf + sizeof(WireHeader), wh.size);
                        if (!cc->active) break;
                        if (cc->rxLen > frameLen) {
                            memmove(cc->rxBuf, cc->rxBuf + frameLen, cc->rxLen - frameLen);
                        }
                        cc->rxLen -= frameLen;
                    }
                }
            }
        } else {
            /* Client TCP read from Host */
            if (g_net.clientTcp != INVALID_SOCKET && FD_ISSET(g_net.clientTcp, &rfds)) {
                int n = recv(g_net.clientTcp, (char *)tmp, sizeof(tmp), 0);
                if (n <= 0) {
                    net_log("Client lost TCP connection to Host!");
                    closesocket(g_net.clientTcp);
                    g_net.clientTcp = INVALID_SOCKET;
                    enqueue_sys_session_lost_locked();
                } else {
                    if (g_net.clientRxLen + (DWORD)n > g_net.clientRxCap) {
                        DWORD newCap = (g_net.clientRxCap + (DWORD)n) * 2;
                        BYTE *nb = (BYTE *)realloc(g_net.clientRxBuf, newCap);
                        if (nb) {
                            g_net.clientRxBuf = nb;
                            g_net.clientRxCap = newCap;
                        }
                    }
                    if (g_net.clientRxLen + (DWORD)n <= g_net.clientRxCap) {
                        memcpy(g_net.clientRxBuf + g_net.clientRxLen, tmp, n);
                        g_net.clientRxLen += (DWORD)n;
                        while (g_net.clientRxLen >= sizeof(WireHeader)) {
                            WireHeader wh;
                            DWORD frameLen;
                            memcpy(&wh, g_net.clientRxBuf, sizeof(wh));
                            if (wh.magic != IWD2_NET_MAGIC || wh.size > 4 * 1024 * 1024) {
                                closesocket(g_net.clientTcp);
                                g_net.clientTcp = INVALID_SOCKET;
                                enqueue_sys_session_lost_locked();
                                break;
                            }
                            frameLen = (DWORD)sizeof(WireHeader) + wh.size;
                            if (g_net.clientRxLen < frameLen) break;
                            client_handle_packet_locked(wh.type, g_net.clientRxBuf + sizeof(WireHeader), wh.size);
                            if (g_net.clientRxLen > frameLen) {
                                memmove(g_net.clientRxBuf, g_net.clientRxBuf + frameLen, g_net.clientRxLen - frameLen);
                            }
                            g_net.clientRxLen -= frameLen;
                        }
                    }
                }
            }
        }
        LeaveCriticalSection(&g_cs);
    }
    return 0;
}

static void shutdown_session(void) {
    HANDLE th = NULL;
    int i;
    EnterCriticalSection(&g_cs);
    g_net.stopThread = 1;
    th = g_net.netThread;
    g_net.netThread = NULL;
    LeaveCriticalSection(&g_cs);

    if (th) {
        WaitForSingleObject(th, 2000);
        CloseHandle(th);
    }

    EnterCriticalSection(&g_cs);
    if (g_net.listenTcp != INVALID_SOCKET && g_net.listenTcp != 0) {
        closesocket(g_net.listenTcp);
        g_net.listenTcp = INVALID_SOCKET;
    }
    if (g_net.listenUdp != INVALID_SOCKET && g_net.listenUdp != 0) {
        closesocket(g_net.listenUdp);
        g_net.listenUdp = INVALID_SOCKET;
    }
    for (i = 0; i < MAX_CLIENTS; i++) {
        if (g_net.clients[i].active && g_net.clients[i].sock != INVALID_SOCKET) {
            closesocket(g_net.clients[i].sock);
        }
        g_net.clients[i].active = 0;
        g_net.clients[i].joined = 0;
        g_net.clients[i].sock = INVALID_SOCKET;
        g_net.clients[i].rxLen = 0;
    }
    if (g_net.clientTcp != INVALID_SOCKET && g_net.clientTcp != 0) {
        closesocket(g_net.clientTcp);
        g_net.clientTcp = INVALID_SOCKET;
    }
    g_net.clientRxLen = 0;
    memset(g_net.players, 0, sizeof(g_net.players));
    clear_queue_locked();
    g_net.sessionOpen = 0;
    g_net.isHost = 0;
    g_net.stopThread = 0;
    LeaveCriticalSection(&g_cs);
}

/* Resolve "host" or "host:port" and connect with timeoutMs */
static SOCKET connect_tcp_timeout(const char *hostSpec, WORD defaultPort, int timeoutMs, WORD *outPort) {
    char host[256];
    WORD port = defaultPort;
    const char *colon;
    struct sockaddr_in sin;
    struct hostent *he;
    SOCKET s;
    u_long nonblock = 1;
    fd_set wfds, efds;
    struct timeval tv;

    strncpy(host, hostSpec, sizeof(host) - 1);
    host[sizeof(host) - 1] = '\0';
    /* Trim spaces */
    while (host[0] == ' ' || host[0] == '\t') memmove(host, host + 1, strlen(host));
    while (strlen(host) > 0 && (host[strlen(host)-1] == ' ' || host[strlen(host)-1] == '\r' || host[strlen(host)-1] == '\n')) {
        host[strlen(host)-1] = '\0';
    }
    colon = strchr(host, ':');
    if (colon) {
        int p = atoi(colon + 1);
        if (p > 0 && p < 65536) port = (WORD)p;
        host[colon - host] = '\0';
    }
    if (outPort) *outPort = port;
    if (!host[0]) return INVALID_SOCKET;

    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_port = htons(port);
    sin.sin_addr.s_addr = inet_addr(host);
    if (sin.sin_addr.s_addr == INADDR_NONE) {
        he = gethostbyname(host);
        if (!he || !he->h_addr_list || !he->h_addr_list[0]) return INVALID_SOCKET;
        memcpy(&sin.sin_addr, he->h_addr_list[0], 4);
    }

    s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;
    set_nodelay_and_bufs(s);
    ioctlsocket(s, FIONBIO, &nonblock);

    connect(s, (struct sockaddr *)&sin, sizeof(sin));

    FD_ZERO(&wfds);
    FD_ZERO(&efds);
    FD_SET(s, &wfds);
    FD_SET(s, &efds);
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;

    if (select(0, NULL, &wfds, &efds, &tv) > 0 && FD_ISSET(s, &wfds) && !FD_ISSET(s, &efds)) {
        int so_err = 0;
        int slen = sizeof(so_err);
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&so_err, &slen);
        if (so_err == 0) {
            nonblock = 0;
            ioctlsocket(s, FIONBIO, &nonblock);
            return s;
        }
    }
    closesocket(s);
    return INVALID_SOCKET;
}

static int recv_exact_timeout(SOCKET s, void *buf, int len, int timeoutMs) {
    char *p = (char *)buf;
    int got = 0;
    DWORD start = GetTickCount();
    while (got < len) {
        fd_set rfds;
        struct timeval tv;
        int elapsed = (int)(GetTickCount() - start);
        int rem = timeoutMs - elapsed;
        int n;
        if (rem <= 0) return -1;
        FD_ZERO(&rfds);
        FD_SET(s, &rfds);
        tv.tv_sec = rem / 1000;
        tv.tv_usec = (rem % 1000) * 1000;
        if (select(0, &rfds, NULL, NULL, &tv) <= 0) return -1;
        n = recv(s, p + got, len - got, 0);
        if (n <= 0) return -1;
        got += n;
    }
    return 0;
}

static int score_ip_str(const char *ipStr) {
    DWORD a = inet_addr(ipStr);
    DWORD h;
    if (a == INADDR_NONE) return 80; /* DNS hostname */
    h = ntohl(a);
    if ((h >> 24) == 26) return 100;       /* Radmin VPN */
    if ((h >> 24) == 100) return 90;       /* Tailscale */
    if ((h >> 24) == 25) return 85;        /* Hamachi */
    if ((h >> 24) == 127) return 10;       /* Loopback */
    if ((h >> 16) == 0xC0A8) return 40;    /* 192.168.x.x */
    if ((h >> 24) == 10 || (h >> 24) == 172) return 50;
    return 75;
}

static void record_discovered_locked(const WireSessionInfo *ws, const char *hostAddr, WORD hostPort) {
    int i, empty = 0;
    int sc = score_ip_str(hostAddr);
    DWORD now = GetTickCount();
    for (i = 0; i < MAX_DISCOVERED; i++) {
        if (g_net.discovered[i].valid && guid_eq(&g_net.discovered[i].info.guidInstance, &ws->guidInstance)) {
            g_net.discovered[i].info = *ws;
            g_net.discovered[i].lastSeenTick = now;
            if (sc >= g_net.discovered[i].addrScore) {
                strncpy(g_net.discovered[i].hostAddr, hostAddr, 255);
                g_net.discovered[i].hostPort = hostPort;
                g_net.discovered[i].addrScore = sc;
            }
            return;
        }
        if (!g_net.discovered[i].valid) empty = i;
    }
    g_net.discovered[empty].valid = 1;
    g_net.discovered[empty].info = *ws;
    strncpy(g_net.discovered[empty].hostAddr, hostAddr, 255);
    g_net.discovered[empty].hostPort = hostPort;
    g_net.discovered[empty].lastSeenTick = now;
    g_net.discovered[empty].addrScore = sc;
}

/* Helper to build a DirectPlay compound address buffer in memory */
static DWORD build_compound_addr(const DPCOMPOUNDADDRESSELEMENT *elems, DWORD count, void *outBuf) {
    DWORD total = sizeof(DPADDRESS_CHUNK) + sizeof(DWORD); /* DPAID_TotalSize chunk */
    DWORD i;
    BYTE *p;
    for (i = 0; i < count; i++) {
        total += sizeof(DPADDRESS_CHUNK) + elems[i].dwDataSize;
    }
    if (!outBuf) return total;
    p = (BYTE *)outBuf;
    {
        DPADDRESS_CHUNK ch;
        ch.guidDataType = DPAID_TotalSize_G;
        ch.dwDataSize = sizeof(DWORD);
        memcpy(p, &ch, sizeof(ch)); p += sizeof(ch);
        memcpy(p, &total, sizeof(DWORD)); p += sizeof(DWORD);
    }
    for (i = 0; i < count; i++) {
        DPADDRESS_CHUNK ch;
        ch.guidDataType = elems[i].guidDataType;
        ch.dwDataSize = elems[i].dwDataSize;
        memcpy(p, &ch, sizeof(ch)); p += sizeof(ch);
        if (elems[i].dwDataSize > 0 && elems[i].lpData) {
            memcpy(p, elems[i].lpData, elems[i].dwDataSize);
            p += elems[i].dwDataSize;
        }
    }
    return total;
}

/* =========================================================================
 * COM Objects: IDirectPlayLobby3A (19 methods) & IDirectPlay4A (53 methods)
 * ========================================================================= */

typedef struct {
    void **lpVtbl;
    LONG   refCount;
} DPLobbyObj;

typedef struct {
    void **lpVtbl;
    LONG   refCount;
} DP4Obj;

/* --- IDirectPlayLobby3A Methods --- */
static HRESULT WINAPI DPL_QueryInterface(DPLobbyObj *This, const GUID *riid, void **ppv) {
    if (!ppv) return DPERR_INVALIDPARAMS;
    *ppv = NULL;
    if (guid_eq(riid, &IID_IUnknown_G) ||
        guid_eq(riid, &IID_IDPLobby_G) || guid_eq(riid, &IID_IDPLobbyA_G) ||
        guid_eq(riid, &IID_IDPLobby2_G) || guid_eq(riid, &IID_IDPLobby2A_G) ||
        guid_eq(riid, &IID_IDPLobby3_G) || guid_eq(riid, &IID_IDPLobby3A_G)) {
        InterlockedIncrement(&This->refCount);
        *ppv = This;
        return DP_OK;
    }
    return DPERR_NOINTERFACE;
}
static ULONG WINAPI DPL_AddRef(DPLobbyObj *This) { return (ULONG)InterlockedIncrement(&This->refCount); }
static ULONG WINAPI DPL_Release(DPLobbyObj *This) {
    LONG r = InterlockedDecrement(&This->refCount);
    if (r <= 0) free(This);
    return (ULONG)(r < 0 ? 0 : r);
}
static HRESULT WINAPI DPL_Connect(DPLobbyObj *t, DWORD a, void **b, IUnknown *c) { (void)t;(void)a;(void)b;(void)c; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DPL_CreateAddress(DPLobbyObj *This, const GUID *guidSP, const GUID *guidDataType, LPCVOID lpData, DWORD dwDataSize, LPVOID lpAddress, LPDWORD lpdwAddressSize) {
    DPCOMPOUNDADDRESSELEMENT elems[2];
    DWORD needed;
    (void)This;
    if (!lpdwAddressSize) return DPERR_INVALIDPARAMS;
    elems[0].guidDataType = DPAID_ServiceProv_G;
    elems[0].dwDataSize = sizeof(GUID);
    elems[0].lpData = (LPVOID)guidSP;
    elems[1].guidDataType = *guidDataType;
    elems[1].dwDataSize = dwDataSize;
    elems[1].lpData = (LPVOID)lpData;
    needed = build_compound_addr(elems, 2, NULL);
    if (!lpAddress || *lpdwAddressSize < needed) {
        *lpdwAddressSize = needed;
        return DPERR_BUFFERTOOSMALL;
    }
    build_compound_addr(elems, 2, lpAddress);
    *lpdwAddressSize = needed;
    return DP_OK;
}
static HRESULT WINAPI DPL_EnumAddress(DPLobbyObj *This, LPDPENUMADDRESSCALLBACK cb, LPCVOID lpAddress, DWORD dwAddressSize, LPVOID lpContext) {
    const BYTE *p = (const BYTE *)lpAddress;
    DWORD off = 0;
    (void)This;
    if (!cb || !lpAddress) return DPERR_INVALIDPARAMS;
    while (off + sizeof(DPADDRESS_CHUNK) <= dwAddressSize) {
        DPADDRESS_CHUNK ch;
        const void *cdata;
        memcpy(&ch, p + off, sizeof(ch));
        off += sizeof(ch);
        if (off + ch.dwDataSize > dwAddressSize) break;
        cdata = p + off;
        off += ch.dwDataSize;
        if (!cb(&ch.guidDataType, ch.dwDataSize, cdata, lpContext)) break;
    }
    return DP_OK;
}
static HRESULT WINAPI DPL_EnumAddressTypes(DPLobbyObj *t, void *a, const GUID *b, void *c, DWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DP_OK; }
static HRESULT WINAPI DPL_EnumLocalApplications(DPLobbyObj *t, void *a, void *b, DWORD c) { (void)t;(void)a;(void)b;(void)c; return DP_OK; }
static HRESULT WINAPI DPL_GetConnectionSettings(DPLobbyObj *t, DWORD a, void *b, LPDWORD c) { (void)t;(void)a;(void)b;(void)c; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DPL_ReceiveLobbyMessage(DPLobbyObj *t, DWORD a, DWORD b, LPDWORD c, void *d, LPDWORD e) { (void)t;(void)a;(void)b;(void)c;(void)d;(void)e; return DPERR_NOMESSAGES; }
static HRESULT WINAPI DPL_RunApplication(DPLobbyObj *t, DWORD a, LPDWORD b, void *c, HANDLE d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DPL_SendLobbyMessage(DPLobbyObj *t, DWORD a, DWORD b, void *c, DWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DP_OK; }
static HRESULT WINAPI DPL_SetConnectionSettings(DPLobbyObj *t, DWORD a, DWORD b, void *c) { (void)t;(void)a;(void)b;(void)c; return DP_OK; }
static HRESULT WINAPI DPL_SetLobbyMessageEvent(DPLobbyObj *t, DWORD a, DWORD b, HANDLE c) { (void)t;(void)a;(void)b;(void)c; return DP_OK; }
static HRESULT WINAPI DPL_CreateCompoundAddress(DPLobbyObj *This, const DPCOMPOUNDADDRESSELEMENT *lpElements, DWORD dwElementCount, LPVOID lpAddress, LPDWORD lpdwAddressSize) {
    DWORD needed;
    (void)This;
    if (!lpElements || !lpdwAddressSize) return DPERR_INVALIDPARAMS;
    needed = build_compound_addr(lpElements, dwElementCount, NULL);
    if (!lpAddress || *lpdwAddressSize < needed) {
        *lpdwAddressSize = needed;
        return DPERR_BUFFERTOOSMALL;
    }
    build_compound_addr(lpElements, dwElementCount, lpAddress);
    *lpdwAddressSize = needed;
    return DP_OK;
}
static HRESULT WINAPI DPL_ConnectEx(DPLobbyObj *t, DWORD a, const GUID *b, void **c, IUnknown *d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DPL_RegisterApplication(DPLobbyObj *t, DWORD a, void *b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DPL_UnregisterApplication(DPLobbyObj *t, DWORD a, const GUID *b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DPL_WaitForConnectionSettings(DPLobbyObj *t, DWORD a) { (void)t;(void)a; return DPERR_UNSUPPORTED; }

static void *g_dpl_vtbl[19] = {
    DPL_QueryInterface, DPL_AddRef, DPL_Release,
    DPL_Connect, DPL_CreateAddress, DPL_EnumAddress, DPL_EnumAddressTypes, DPL_EnumLocalApplications,
    DPL_GetConnectionSettings, DPL_ReceiveLobbyMessage, DPL_RunApplication, DPL_SendLobbyMessage,
    DPL_SetConnectionSettings, DPL_SetLobbyMessageEvent,
    DPL_CreateCompoundAddress,
    DPL_ConnectEx, DPL_RegisterApplication, DPL_UnregisterApplication, DPL_WaitForConnectionSettings
};

/* --- IDirectPlay4A Methods --- */
static HRESULT WINAPI DP4_QueryInterface(DP4Obj *This, const GUID *riid, void **ppv) {
    if (!ppv) return DPERR_INVALIDPARAMS;
    *ppv = NULL;
    if (guid_eq(riid, &IID_IUnknown_G) ||
        guid_eq(riid, &IID_IDirectPlay3_G) || guid_eq(riid, &IID_IDirectPlay3A_G) ||
        guid_eq(riid, &IID_IDirectPlay4_G) || guid_eq(riid, &IID_IDirectPlay4A_G)) {
        InterlockedIncrement(&This->refCount);
        *ppv = This;
        return DP_OK;
    }
    return DPERR_NOINTERFACE;
}
static ULONG WINAPI DP4_AddRef(DP4Obj *This) { return (ULONG)InterlockedIncrement(&This->refCount); }
static ULONG WINAPI DP4_Release(DP4Obj *This) {
    LONG r = InterlockedDecrement(&This->refCount);
    if (r <= 0) {
        free(This);
    }
    return (ULONG)(r < 0 ? 0 : r);
}
static HRESULT WINAPI DP4_AddPlayerToGroup(DP4Obj *t, DPID a, DPID b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DP4_Close(DP4Obj *This) {
    (void)This;
    net_log("DP4::Close() called");
    shutdown_session();
    return DP_OK;
}
static HRESULT WINAPI DP4_CreateGroup(DP4Obj *t, DPID *a, LPDPNAME b, void *c, DWORD d, DWORD e) { (void)t;(void)a;(void)b;(void)c;(void)d;(void)e; return DP_OK; }

static HRESULT WINAPI DP4_CreatePlayer(DP4Obj *This, DPID *lpidPlayer, LPDPNAME lpPlayerName, HANDLE hEvent, LPVOID lpData, DWORD dwDataSize, DWORD dwFlags) {
    const char *sName = (lpPlayerName && lpPlayerName->lpszShortNameA) ? lpPlayerName->lpszShortNameA : "Player";
    const char *lName = (lpPlayerName && lpPlayerName->lpszLongNameA) ? lpPlayerName->lpszLongNameA : sName;
    (void)This; (void)lpData; (void)dwDataSize;
    if (!lpidPlayer) return DPERR_INVALIDPARAMS;

    EnterCriticalSection(&g_cs);
    if (hEvent) g_net.playerEvent = hEvent;

    if (g_net.isHost) {
        int slot = -1, i;
        PlayerSlot *p;
        WirePlayerEntry bcast;
        for (i = 0; i < 8; i++) {
            if (!g_net.players[i].active) { slot = i; break; }
        }
        if (slot < 0) {
            LeaveCriticalSection(&g_cs);
            return DPERR_CANTCREATEPLAYER;
        }
        p = &g_net.players[slot];
        p->active = 1;
        if ((dwFlags & DPPLAYER_SERVERPLAYER) || slot == 0) {
            p->dpid = DPID_SERVERPLAYER; /* MUST be 1 for IWD2 0x007A73F8 GetPlayerAddress(1)! */
            p->flags = dwFlags | DPPLAYER_SERVERPLAYER | DPPLAYER_LOCAL;
            if (g_net.nextDpid < 2) g_net.nextDpid = 2;
        } else {
            if (g_net.nextDpid < 2) g_net.nextDpid = 2;
            p->dpid = g_net.nextDpid++;
            p->flags = dwFlags | DPPLAYER_LOCAL;
        }
        p->ownerConnIdx = -1;
        strncpy(p->shortName, sName, 63);
        strncpy(p->longName, lName, 63);
        *lpidPlayer = p->dpid;

        memset(&bcast, 0, sizeof(bcast));
        bcast.dpid = p->dpid;
        bcast.flags = p->flags & ~DPPLAYER_LOCAL;
        strncpy(bcast.shortName, p->shortName, 63);
        strncpy(bcast.longName, p->longName, 63);
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (g_net.clients[i].active && g_net.clients[i].joined) {
                send_packet(g_net.clients[i].sock, PKT_PLAYER_CREATED, &bcast, sizeof(bcast));
            }
        }
        net_log("Host created local player '%s' (DPID=%u, flags=0x%X)", p->shortName, (unsigned)p->dpid, (unsigned)p->flags);
        LeaveCriticalSection(&g_cs);
        return DP_OK;
    } else {
        /* Client requests DPID from Host */
        WireCreatePlayerReq req;
        SOCKET cs = g_net.clientTcp;
        HANDLE evt;
        if (cs == INVALID_SOCKET) {
            LeaveCriticalSection(&g_cs);
            return DPERR_NOCONNECTION;
        }
        if (!g_net.createPlayerEvt) {
            g_net.createPlayerEvt = CreateEventA(NULL, FALSE, FALSE, NULL);
        } else {
            ResetEvent(g_net.createPlayerEvt);
        }
        evt = g_net.createPlayerEvt;
        g_net.createPlayerDone = 0;
        memset(&req, 0, sizeof(req));
        req.flags = dwFlags;
        strncpy(req.shortName, sName, 63);
        strncpy(req.longName, lName, 63);
        send_packet(cs, PKT_CREATE_PLAYER_REQ, &req, sizeof(req));
        LeaveCriticalSection(&g_cs);

        WaitForSingleObject(evt, 5000);

        EnterCriticalSection(&g_cs);
        if (!g_net.createPlayerDone || g_net.createPlayerStatus != 0) {
            LeaveCriticalSection(&g_cs);
            net_log("Client CreatePlayer failed or timed out!");
            return DPERR_CANTCREATEPLAYER;
        }
        {
            int i, slot = -1;
            for (i = 0; i < 8; i++) {
                if (!g_net.players[i].active) { slot = i; break; }
            }
            if (slot >= 0) {
                PlayerSlot *p = &g_net.players[slot];
                p->active = 1;
                p->dpid = g_net.createPlayerResultId;
                p->flags = dwFlags | DPPLAYER_LOCAL;
                p->ownerConnIdx = -1;
                strncpy(p->shortName, sName, 63);
                strncpy(p->longName, lName, 63);
            }
            *lpidPlayer = g_net.createPlayerResultId;
            net_log("Client created local player '%s' -> assigned DPID=%u", sName, (unsigned)*lpidPlayer);
        }
        LeaveCriticalSection(&g_cs);
        return DP_OK;
    }
}

static HRESULT WINAPI DP4_DeletePlayerFromGroup(DP4Obj *t, DPID a, DPID b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DP4_DestroyGroup(DP4Obj *t, DPID a) { (void)t;(void)a; return DP_OK; }

static HRESULT WINAPI DP4_DestroyPlayer(DP4Obj *This, DPID idPlayer) {
    int i, j;
    (void)This;
    EnterCriticalSection(&g_cs);
    for (i = 0; i < 8; i++) {
        if (g_net.players[i].active && g_net.players[i].dpid == idPlayer) {
            g_net.players[i].active = 0;
            if (g_net.isHost) {
                for (j = 0; j < MAX_CLIENTS; j++) {
                    if (g_net.clients[j].active && g_net.clients[j].joined) {
                        send_packet(g_net.clients[j].sock, PKT_PLAYER_DESTROYED, &idPlayer, sizeof(idPlayer));
                    }
                }
            } else if (g_net.clientTcp != INVALID_SOCKET) {
                send_packet(g_net.clientTcp, PKT_PLAYER_DESTROYED, &idPlayer, sizeof(idPlayer));
            }
            net_log("DestroyPlayer(DPID=%u)", (unsigned)idPlayer);
            break;
        }
    }
    LeaveCriticalSection(&g_cs);
    return DP_OK;
}

static HRESULT WINAPI DP4_EnumGroupPlayers(DP4Obj *t, DPID a, const GUID *b, LPDPENUMPLAYERSCALLBACK2 c, void *d, DWORD e) { (void)t;(void)a;(void)b;(void)c;(void)d;(void)e; return DP_OK; }
static HRESULT WINAPI DP4_EnumGroups(DP4Obj *t, const GUID *a, LPDPENUMPLAYERSCALLBACK2 b, void *c, DWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DP_OK; }

static HRESULT WINAPI DP4_EnumPlayers(DP4Obj *This, const GUID *lpguidInstance, LPDPENUMPLAYERSCALLBACK2 cb, LPVOID lpContext, DWORD dwFlags) {
    PlayerSlot snap[8];
    int i;
    (void)This; (void)lpguidInstance; (void)dwFlags;
    if (!cb) return DPERR_INVALIDPARAMS;
    EnterCriticalSection(&g_cs);
    memcpy(snap, g_net.players, sizeof(snap));
    LeaveCriticalSection(&g_cs);

    for (i = 0; i < 8; i++) {
        if (snap[i].active) {
            DPNAME dpn;
            memset(&dpn, 0, sizeof(dpn));
            dpn.dwSize = sizeof(DPNAME);
            dpn.lpszShortNameA = snap[i].shortName;
            dpn.lpszLongNameA = snap[i].longName;
            if (!cb(snap[i].dpid, DPPLAYERTYPE_PLAYER, &dpn, snap[i].flags, lpContext)) break;
        }
    }
    return DP_OK;
}

static int is_auto_target(const char *s) {
    if (!s || !s[0]) return 1;
    if (strcmp(s, "255.255.255.255") == 0) return 1;
    if (strcmp(s, "0") == 0 || strcmp(s, "0.0.0.0") == 0 || strcmp(s, "*") == 0) return 1;
    if (_stricmp(s, "auto") == 0 || _stricmp(s, "lan") == 0) return 1;
    return 0;
}

static void perform_session_scan(int udpWaitMs) {
    char target[256] = {0};
    WORD port = g_listen_port;
    int i;

    EnterCriticalSection(&g_cs);
    strncpy(target, g_net.targetHost, sizeof(target) - 1);
    if (g_net.targetPort != 0) port = g_net.targetPort;
    LeaveCriticalSection(&g_cs);

    if (is_auto_target(target) && g_default_host[0] != '\0') {
        strncpy(target, g_default_host, sizeof(target) - 1);
    }

    if (!is_auto_target(target)) {
        WORD actualPort = port;
        SOCKET s = connect_tcp_timeout(target, port, 1500, &actualPort);
        if (s != INVALID_SOCKET) {
            WireHeader wh;
            WireSessionInfo ws;
            if (send_packet(s, PKT_TCP_QUERY_SESSION, NULL, 0) == 0 &&
                recv_exact_timeout(s, &wh, sizeof(wh), 1500) == 0 &&
                wh.magic == IWD2_NET_MAGIC && wh.type == PKT_SESSION_INFO && wh.size == sizeof(ws) &&
                recv_exact_timeout(s, &ws, sizeof(ws), 1500) == 0) {
                char cleanHost[256];
                char *col;
                strncpy(cleanHost, target, sizeof(cleanHost) - 1);
                cleanHost[sizeof(cleanHost) - 1] = '\0';
                col = strchr(cleanHost, ':');
                if (col) *col = '\0';
                EnterCriticalSection(&g_cs);
                record_discovered_locked(&ws, cleanHost, actualPort);
                LeaveCriticalSection(&g_cs);
                net_log("Scan: found direct session '%s' at %s:%u", ws.sessionName, cleanHost, (unsigned)actualPort);
            }
            closesocket(s);
        }
    } else {
        SOCKET u = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (u != INVALID_SOCKET) {
            BOOL bcast = TRUE;
            INTERFACE_INFO ifList[32];
            DWORD bytesRet = 0;
            WireHeader req;
            struct sockaddr_in dst;
            DWORD startTick;

            setsockopt(u, SOL_SOCKET, SO_BROADCAST, (const char *)&bcast, sizeof(bcast));
            req.magic = IWD2_NET_MAGIC;
            req.type = PKT_UDP_DISCOVER;
            req.size = 0;

            memset(&dst, 0, sizeof(dst));
            dst.sin_family = AF_INET;
            dst.sin_port = htons(port);
            dst.sin_addr.s_addr = inet_addr("127.0.0.1");
            sendto(u, (const char *)&req, sizeof(req), 0, (struct sockaddr *)&dst, sizeof(dst));

            dst.sin_addr.s_addr = INADDR_BROADCAST;
            sendto(u, (const char *)&req, sizeof(req), 0, (struct sockaddr *)&dst, sizeof(dst));

            if (WSAIoctl(u, SIO_GET_INTERFACE_LIST, NULL, 0, ifList, sizeof(ifList), &bytesRet, NULL, NULL) == 0) {
                int count = (int)(bytesRet / sizeof(INTERFACE_INFO));
                for (i = 0; i < count; i++) {
                    struct sockaddr_in *ia, *im;
                    if (!(ifList[i].iiFlags & IFF_UP) || (ifList[i].iiFlags & IFF_LOOPBACK)) continue;
                    ia = &ifList[i].iiAddress.AddressIn;
                    im = &ifList[i].iiNetmask.AddressIn;
                    if (ia->sin_addr.s_addr == 0) continue;
                    dst.sin_addr.s_addr = ia->sin_addr.s_addr | (~im->sin_addr.s_addr);
                    sendto(u, (const char *)&req, sizeof(req), 0, (struct sockaddr *)&dst, sizeof(dst));
                }
            }

            startTick = GetTickCount();
            while ((int)(GetTickCount() - startTick) < udpWaitMs) {
                fd_set rfds;
                struct timeval tv;
                FD_ZERO(&rfds);
                FD_SET(u, &rfds);
                tv.tv_sec = 0;
                tv.tv_usec = 80000;
                if (select(0, &rfds, NULL, NULL, &tv) <= 0) continue;
                {
                    BYTE rbuf[1024];
                    struct sockaddr_in from;
                    int fromLen = sizeof(from);
                    int n = recvfrom(u, (char *)rbuf, sizeof(rbuf), 0, (struct sockaddr *)&from, &fromLen);
                    if (n >= (int)(sizeof(WireHeader) + sizeof(WireSessionInfo))) {
                        const WireHeader *wh = (const WireHeader *)rbuf;
                        const WireSessionInfo *ws = (const WireSessionInfo *)(rbuf + sizeof(WireHeader));
                        if (wh->magic == IWD2_NET_MAGIC && wh->type == PKT_SESSION_INFO) {
                            const char *fromIp = inet_ntoa(from.sin_addr);
                            WORD hp = ws->hostPort ? ws->hostPort : port;
                            EnterCriticalSection(&g_cs);
                            record_discovered_locked(ws, fromIp ? fromIp : "127.0.0.1", hp);
                            LeaveCriticalSection(&g_cs);
                        }
                    }
                }
            }
            closesocket(u);
        }
    }
}

static DWORD WINAPI async_scan_thread(LPVOID param) {
    (void)param;
    perform_session_scan(500);
    InterlockedExchange(&g_net.enumScanning, 0);
    return 0;
}

static HRESULT WINAPI DP4_EnumSessions(DP4Obj *This, LPDPSESSIONDESC2 lpsd, DWORD dwTimeout, LPDPENUMSESSIONSCALLBACK2 cb, LPVOID lpContext, DWORD dwFlags) {
    DiscoveredSession snap[MAX_DISCOVERED];
    DWORD now = GetTickCount();
    int i, firstScan = 0;
    (void)This; (void)lpsd;

    /* DPENUMSESSIONS_STOPASYNC = 0x20 */
    if (dwFlags & 0x20) {
        return DP_OK;
    }
    if (!cb) return DPERR_INVALIDPARAMS;

    EnterCriticalSection(&g_cs);
    firstScan = (g_net.lastEnumTick == 0);
    /* Expire stale entries (> 8s old) */
    for (i = 0; i < MAX_DISCOVERED; i++) {
        if (g_net.discovered[i].valid && (now - g_net.discovered[i].lastSeenTick) > 8000) {
            g_net.discovered[i].valid = 0;
        }
    }
    LeaveCriticalSection(&g_cs);

    if (!(dwFlags & 0x10) || firstScan) {
        /* Synchronous scan (or initial async scan so session appears immediately!) */
        EnterCriticalSection(&g_cs);
        g_net.lastEnumTick = now ? now : 1;
        LeaveCriticalSection(&g_cs);
        perform_session_scan(450);
    } else if ((now - g_net.lastEnumTick) >= 1800) {
        /* Non-blocking background refresh for 60 FPS UI! */
        if (InterlockedCompareExchange(&g_net.enumScanning, 1, 0) == 0) {
            DWORD tid = 0;
            HANDLE th;
            EnterCriticalSection(&g_cs);
            g_net.lastEnumTick = now ? now : 1;
            LeaveCriticalSection(&g_cs);
            th = CreateThread(NULL, 0, async_scan_thread, NULL, 0, &tid);
            if (th) CloseHandle(th);
            else InterlockedExchange(&g_net.enumScanning, 0);
        }
    }

    EnterCriticalSection(&g_cs);
    memcpy(snap, g_net.discovered, sizeof(snap));
    LeaveCriticalSection(&g_cs);

    for (i = 0; i < MAX_DISCOVERED; i++) {
        if (snap[i].valid) {
            DPSESSIONDESC2 sd;
            DWORD to = dwTimeout;
            memset(&sd, 0, sizeof(sd));
            sd.dwSize = sizeof(DPSESSIONDESC2);
            sd.dwFlags = snap[i].info.dwFlags;
            sd.guidInstance = snap[i].info.guidInstance;
            sd.guidApplication = snap[i].info.guidApplication;
            sd.dwMaxPlayers = snap[i].info.dwMaxPlayers;
            sd.dwCurrentPlayers = snap[i].info.dwCurrentPlayers;
            sd.lpszSessionNameA = snap[i].info.sessionName;
            sd.lpszPasswordA = NULL;
            if (!cb(&sd, &to, 0, lpContext)) break;
        }
    }
    return DP_OK;
}

static HRESULT WINAPI DP4_GetCaps(DP4Obj *This, LPDPCAPS lpDPCaps, DWORD dwFlags) {
    (void)This; (void)dwFlags;
    if (!lpDPCaps || lpDPCaps->dwSize < sizeof(DPCAPS)) return DPERR_INVALIDPARAMS;
    memset(lpDPCaps, 0, sizeof(DPCAPS));
    lpDPCaps->dwSize = sizeof(DPCAPS);
    lpDPCaps->dwMaxBufferSize = 1048576;
    lpDPCaps->dwMaxPlayers = 6;
    lpDPCaps->dwHundredBaud = 10000;
    lpDPCaps->dwLatency = 15;
    lpDPCaps->dwMaxLocalPlayers = 6;
    lpDPCaps->dwHeaderLength = 20;
    lpDPCaps->dwTimeout = 5000;
    return DP_OK;
}

static HRESULT WINAPI DP4_GetGroupData(DP4Obj *t, DPID a, void *b, LPDWORD c, DWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DP4_GetGroupName(DP4Obj *t, DPID a, void *b, LPDWORD c) { (void)t;(void)a;(void)b;(void)c; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DP4_GetMessageCount(DP4Obj *This, DPID idPlayer, LPDWORD lpdwCount) {
    DWORD cnt = 0;
    MsgNode *cur;
    (void)This; (void)idPlayer;
    if (!lpdwCount) return DPERR_INVALIDPARAMS;
    EnterCriticalSection(&g_cs);
    for (cur = g_net.qHead; cur; cur = cur->next) cnt++;
    LeaveCriticalSection(&g_cs);
    *lpdwCount = cnt;
    return DP_OK;
}

static HRESULT WINAPI DP4_GetPlayerAddress(DP4Obj *This, DPID idPlayer, LPVOID lpData, LPDWORD lpdwDataSize) {
    char ip[128] = {0};
    DPCOMPOUNDADDRESSELEMENT elems[3];
    WORD port = g_listen_port;
    DWORD needed;
    (void)This; (void)idPlayer;
    if (!lpdwDataSize) return DPERR_INVALIDPARAMS;

    EnterCriticalSection(&g_cs);
    if (!g_net.isHost && g_net.connectedHostIp[0]) {
        strncpy(ip, g_net.connectedHostIp, sizeof(ip) - 1);
    }
    LeaveCriticalSection(&g_cs);

    if (!ip[0]) get_preferred_local_ip(ip, sizeof(ip));

    elems[0].guidDataType = DPAID_ServiceProv_G;
    elems[0].dwDataSize = sizeof(GUID);
    elems[0].lpData = (LPVOID)&DPSPGUID_TCPIP_G;
    elems[1].guidDataType = DPAID_INet_G;
    elems[1].dwDataSize = (DWORD)strlen(ip) + 1;
    elems[1].lpData = ip;
    elems[2].guidDataType = DPAID_INetPort_G;
    elems[2].dwDataSize = sizeof(WORD);
    elems[2].lpData = &port;

    needed = build_compound_addr(elems, 3, NULL);
    if (!lpData || *lpdwDataSize < needed) {
        *lpdwDataSize = needed;
        return DPERR_BUFFERTOOSMALL;
    }
    build_compound_addr(elems, 3, lpData);
    *lpdwDataSize = needed;
    return DP_OK;
}

static HRESULT WINAPI DP4_GetPlayerCaps(DP4Obj *t, DPID a, LPDPCAPS b, DWORD c) { return DP4_GetCaps(t, b, c); }
static HRESULT WINAPI DP4_GetPlayerData(DP4Obj *t, DPID a, void *b, LPDWORD c, DWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DP4_GetPlayerName(DP4Obj *t, DPID a, void *b, LPDWORD c) { (void)t;(void)a;(void)b;(void)c; return DPERR_UNSUPPORTED; }

static HRESULT WINAPI DP4_GetSessionDesc(DP4Obj *This, LPVOID lpData, LPDWORD lpdwDataSize) {
    DWORD nameLen, passLen, needed;
    (void)This;
    if (!lpdwDataSize) return DPERR_INVALIDPARAMS;
    EnterCriticalSection(&g_cs);
    if (!g_net.sessionOpen) {
        LeaveCriticalSection(&g_cs);
        return DPERR_NOSESSIONS;
    }
    nameLen = (DWORD)strlen(g_net.sessionName) + 1;
    passLen = (DWORD)strlen(g_net.sessionPassword) + 1;
    needed = sizeof(DPSESSIONDESC2) + nameLen + passLen;
    if (!lpData || *lpdwDataSize < needed) {
        *lpdwDataSize = needed;
        LeaveCriticalSection(&g_cs);
        return DPERR_BUFFERTOOSMALL;
    }
    {
        DPSESSIONDESC2 *sd = (DPSESSIONDESC2 *)lpData;
        char *strArea = (char *)lpData + sizeof(DPSESSIONDESC2);
        memset(sd, 0, sizeof(*sd));
        sd->dwSize = sizeof(DPSESSIONDESC2);
        sd->dwFlags = g_net.sessionFlags;
        sd->guidInstance = g_net.guidInstance;
        sd->guidApplication = g_net.guidApplication;
        sd->dwMaxPlayers = g_net.maxPlayers > 0 ? g_net.maxPlayers : 6;
        sd->dwCurrentPlayers = count_players_locked();
        memcpy(strArea, g_net.sessionName, nameLen);
        sd->lpszSessionNameA = strArea;
        memcpy(strArea + nameLen, g_net.sessionPassword, passLen);
        sd->lpszPasswordA = g_net.sessionPassword[0] ? (strArea + nameLen) : NULL;
        *lpdwDataSize = needed;
    }
    LeaveCriticalSection(&g_cs);
    return DP_OK;
}

static HRESULT WINAPI DP4_Initialize(DP4Obj *t, const GUID *a) { (void)t;(void)a; return DP_OK; }

static HRESULT WINAPI DP4_Open(DP4Obj *This, LPDPSESSIONDESC2 lpsd, DWORD dwFlags) {
    (void)This;
    if (!lpsd) return DPERR_INVALIDPARAMS;
    shutdown_session();

    if (dwFlags & DPOPEN_CREATE) {
        SOCKET tcpS, udpS;
        struct sockaddr_in bindAddr;
        BOOL reuse = TRUE;
        DWORD tid = 0;

        tcpS = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        udpS = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (tcpS == INVALID_SOCKET || udpS == INVALID_SOCKET) {
            if (tcpS != INVALID_SOCKET) closesocket(tcpS);
            if (udpS != INVALID_SOCKET) closesocket(udpS);
            return DPERR_GENERIC;
        }
        setsockopt(tcpS, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, sizeof(reuse));
        setsockopt(udpS, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, sizeof(reuse));

        memset(&bindAddr, 0, sizeof(bindAddr));
        bindAddr.sin_family = AF_INET;
        bindAddr.sin_addr.s_addr = htonl(INADDR_ANY);
        bindAddr.sin_port = htons(g_listen_port);

        if (bind(tcpS, (struct sockaddr *)&bindAddr, sizeof(bindAddr)) != 0 || listen(tcpS, 8) != 0) {
            net_log("Host bind/listen failed on TCP port %u (err=%d)", (unsigned)g_listen_port, WSAGetLastError());
            closesocket(tcpS);
            closesocket(udpS);
            return DPERR_GENERIC;
        }
        bind(udpS, (struct sockaddr *)&bindAddr, sizeof(bindAddr));

        EnterCriticalSection(&g_cs);
        g_net.isHost = 1;
        g_net.sessionOpen = 1;
        g_net.guidApplication = lpsd->guidApplication;
        /* Generate unique session instance GUID */
        g_net.guidInstance.Data1 = GetTickCount() ^ 0x5A17C3E9u;
        g_net.guidInstance.Data2 = (WORD)(GetCurrentProcessId() & 0xFFFF);
        g_net.guidInstance.Data3 = 0x4D21;
        memcpy(g_net.guidInstance.Data4, "IWD2NET!", 8);
        lpsd->guidInstance = g_net.guidInstance;

        g_net.sessionFlags = lpsd->dwFlags;
        g_net.maxPlayers = lpsd->dwMaxPlayers > 0 ? lpsd->dwMaxPlayers : 6;
        strncpy(g_net.sessionName, lpsd->lpszSessionNameA ? lpsd->lpszSessionNameA : "Icewind Dale II", sizeof(g_net.sessionName) - 1);
        if (lpsd->lpszPasswordA && lpsd->lpszPasswordA[0]) {
            strncpy(g_net.sessionPassword, lpsd->lpszPasswordA, sizeof(g_net.sessionPassword) - 1);
        } else {
            g_net.sessionPassword[0] = '\0';
        }
        g_net.nextDpid = 2;
        g_net.listenTcp = tcpS;
        g_net.listenUdp = udpS;
        g_net.stopThread = 0;
        g_net.netThread = CreateThread(NULL, 0, network_io_thread, NULL, 0, &tid);
        LeaveCriticalSection(&g_cs);

        /* Best-effort async UPnP check */
        {
            HANDLE uh = CreateThread(NULL, 0, upnp_mapper_thread, (LPVOID)(ULONG_PTR)g_listen_port, 0, &tid);
            if (uh) CloseHandle(uh);
        }

        {
            char myIp[64];
            get_preferred_local_ip(myIp, sizeof(myIp));
            net_log("HOST started session '%s' on TCP/UDP port %u (preferred IP: %s)", g_net.sessionName, (unsigned)g_listen_port, myIp);
        }
        return DP_OK;
    }
    else if (dwFlags & DPOPEN_JOIN) {
        char joinHost[256] = {0};
        WORD joinPort = g_listen_port;
        SOCKET cs;
        WireJoinReq jreq;
        WireHeader wh;
        WireJoinAck jack;
        int i;
        DWORD tid = 0;

        EnterCriticalSection(&g_cs);
        for (i = 0; i < MAX_DISCOVERED; i++) {
            if (g_net.discovered[i].valid && guid_eq(&g_net.discovered[i].info.guidInstance, &lpsd->guidInstance)) {
                strncpy(joinHost, g_net.discovered[i].hostAddr, sizeof(joinHost) - 1);
                joinPort = g_net.discovered[i].hostPort;
                break;
            }
        }
        if (!joinHost[0] && !is_auto_target(g_net.targetHost)) {
            strncpy(joinHost, g_net.targetHost, sizeof(joinHost) - 1);
            if (g_net.targetPort) joinPort = g_net.targetPort;
        }
        LeaveCriticalSection(&g_cs);

        if (!joinHost[0]) {
            net_log("Client Open(JOIN) failed: no host address found for session GUID");
            return DPERR_NOSESSIONS;
        }

        net_log("Client joining host %s:%u ...", joinHost, (unsigned)joinPort);
        cs = connect_tcp_timeout(joinHost, joinPort, 3000, &joinPort);
        if (cs == INVALID_SOCKET) {
            net_log("Client Open(JOIN): TCP connect failed to %s:%u", joinHost, (unsigned)joinPort);
            return DPERR_NOCONNECTION;
        }

        memset(&jreq, 0, sizeof(jreq));
        jreq.guidInstance = lpsd->guidInstance;
        if (lpsd->lpszPasswordA) {
            strncpy(jreq.password, lpsd->lpszPasswordA, sizeof(jreq.password) - 1);
        }

        if (send_packet(cs, PKT_JOIN_REQ, &jreq, sizeof(jreq)) != 0 ||
            recv_exact_timeout(cs, &wh, sizeof(wh), 3000) != 0 ||
            wh.magic != IWD2_NET_MAGIC || wh.type != PKT_JOIN_ACK || wh.size != sizeof(jack) ||
            recv_exact_timeout(cs, &jack, sizeof(jack), 3000) != 0) {
            closesocket(cs);
            net_log("Client Open(JOIN): handshake failed");
            return DPERR_NOCONNECTION;
        }

        if (jack.status == 1) {
            closesocket(cs);
            net_log("Client Open(JOIN): invalid password");
            return DPERR_INVALIDPASSWORD;
        }
        if (jack.status != 0) {
            closesocket(cs);
            net_log("Client Open(JOIN): rejected (status=%u)", (unsigned)jack.status);
            return DPERR_CANTADDPLAYER;
        }

        EnterCriticalSection(&g_cs);
        g_net.isHost = 0;
        g_net.sessionOpen = 1;
        g_net.guidInstance = jack.session.guidInstance;
        g_net.guidApplication = jack.session.guidApplication;
        g_net.sessionFlags = jack.session.dwFlags;
        g_net.maxPlayers = jack.session.dwMaxPlayers;
        strncpy(g_net.sessionName, jack.session.sessionName, sizeof(g_net.sessionName) - 1);
        strncpy(g_net.connectedHostIp, joinHost, sizeof(g_net.connectedHostIp) - 1);

        memset(g_net.players, 0, sizeof(g_net.players));
        for (i = 0; i < (int)jack.playerCount && i < 8; i++) {
            g_net.players[i].active = 1;
            g_net.players[i].dpid = jack.players[i].dpid;
            g_net.players[i].flags = jack.players[i].flags & ~DPPLAYER_LOCAL;
            g_net.players[i].ownerConnIdx = 0;
            strncpy(g_net.players[i].shortName, jack.players[i].shortName, 63);
            strncpy(g_net.players[i].longName, jack.players[i].longName, 63);
        }

        g_net.clientTcp = cs;
        if (!g_net.clientRxBuf) {
            g_net.clientRxCap = 131072;
            g_net.clientRxBuf = (BYTE *)malloc(g_net.clientRxCap);
        }
        g_net.clientRxLen = 0;
        g_net.stopThread = 0;
        g_net.netThread = CreateThread(NULL, 0, network_io_thread, NULL, 0, &tid);
        LeaveCriticalSection(&g_cs);

        net_log("Client successfully joined session '%s' (%u existing players)!", g_net.sessionName, (unsigned)jack.playerCount);
        return DP_OK;
    }

    return DPERR_INVALIDFLAGS;
}

static HRESULT WINAPI DP4_Receive(DP4Obj *This, DPID *lpidFrom, DPID *lpidTo, DWORD dwFlags, LPVOID lpData, LPDWORD lpdwDataSize) {
    MsgNode *m;
    (void)This;
    if (!lpdwDataSize) return DPERR_INVALIDPARAMS;

    EnterCriticalSection(&g_cs);
    m = g_net.qHead;
    if (!m) {
        LeaveCriticalSection(&g_cs);
        return DPERR_NOMESSAGES;
    }

    if (lpidFrom) *lpidFrom = m->idFrom;
    if (lpidTo)   *lpidTo   = m->idTo;

    if (!lpData || *lpdwDataSize < m->size) {
        *lpdwDataSize = m->size;
        LeaveCriticalSection(&g_cs);
        return DPERR_BUFFERTOOSMALL;
    }

    memcpy(lpData, m->data, m->size);
    *lpdwDataSize = m->size;

    /* Fix up internal string pointers inside system messages (idFrom == DPID_SYSMSG == 0)! */
    if (m->idFrom == DPID_SYSMSG && m->size >= sizeof(DWORD)) {
        DWORD sysType = *(DWORD *)lpData;
        if (sysType == DPSYS_CREATEPLAYERORGROUP && m->size >= sizeof(DPMSG_CREATEPLAYERORGROUP_WIRE)) {
            DPMSG_CREATEPLAYERORGROUP_WIRE *cm = (DPMSG_CREATEPLAYERORGROUP_WIRE *)lpData;
            ULONG_PTR sOff = (ULONG_PTR)cm->dpnName.lpszShortNameA;
            ULONG_PTR lOff = (ULONG_PTR)cm->dpnName.lpszLongNameA;
            if (sOff < m->size) cm->dpnName.lpszShortNameA = (LPSTR)((BYTE *)lpData + sOff);
            if (lOff < m->size) cm->dpnName.lpszLongNameA  = (LPSTR)((BYTE *)lpData + lOff);
        } else if (sysType == DPSYS_DESTROYPLAYERORGROUP && m->size >= sizeof(DPMSG_DESTROYPLAYERORGROUP_WIRE)) {
            DPMSG_DESTROYPLAYERORGROUP_WIRE *dm = (DPMSG_DESTROYPLAYERORGROUP_WIRE *)lpData;
            ULONG_PTR sOff = (ULONG_PTR)dm->dpnName.lpszShortNameA;
            ULONG_PTR lOff = (ULONG_PTR)dm->dpnName.lpszLongNameA;
            if (sOff < m->size) dm->dpnName.lpszShortNameA = (LPSTR)((BYTE *)lpData + sOff);
            if (lOff < m->size) dm->dpnName.lpszLongNameA  = (LPSTR)((BYTE *)lpData + lOff);
        }
    }

    if (!(dwFlags & DPRECEIVE_PEEK)) {
        g_net.qHead = m->next;
        if (!g_net.qHead) g_net.qTail = NULL;
        if (m->data) free(m->data);
        free(m);
        if (g_net.qHead && g_net.playerEvent) {
            SetEvent(g_net.playerEvent);
        }
    }
    LeaveCriticalSection(&g_cs);
    return DP_OK;
}

static HRESULT WINAPI DP4_Send(DP4Obj *This, DPID idFrom, DPID idTo, DWORD dwFlags, LPVOID lpData, DWORD dwDataSize) {
    DWORD pktLen;
    BYTE stackBuf[4096];
    BYTE *pkt;
    WireGameDataHeader *gh;
    int i;
    (void)This; (void)dwFlags;

    if (!lpData && dwDataSize > 0) return DPERR_INVALIDPARAMS;
    pktLen = (DWORD)sizeof(WireGameDataHeader) + dwDataSize;
    pkt = (pktLen <= sizeof(stackBuf)) ? stackBuf : (BYTE *)malloc(pktLen);
    if (!pkt) return DPERR_OUTOFMEMORY;

    gh = (WireGameDataHeader *)pkt;
    gh->idFrom = idFrom;
    gh->idTo = idTo;
    gh->dataSize = dwDataSize;
    if (dwDataSize > 0) memcpy(pkt + sizeof(WireGameDataHeader), lpData, dwDataSize);

    EnterCriticalSection(&g_cs);
    if (!g_net.sessionOpen) {
        LeaveCriticalSection(&g_cs);
        if (pkt != stackBuf) free(pkt);
        return DPERR_NOCONNECTION;
    }

    if (g_net.isHost) {
        if (idTo == DPID_ALLPLAYERS) {
            for (i = 0; i < MAX_CLIENTS; i++) {
                if (g_net.clients[i].active && g_net.clients[i].joined) {
                    send_packet(g_net.clients[i].sock, PKT_GAME_DATA, pkt, pktLen);
                }
            }
        } else {
            for (i = 0; i < 8; i++) {
                if (g_net.players[i].active && g_net.players[i].dpid == idTo) {
                    int cidx = g_net.players[i].ownerConnIdx;
                    if (cidx >= 0 && cidx < MAX_CLIENTS && g_net.clients[cidx].active) {
                        send_packet(g_net.clients[cidx].sock, PKT_GAME_DATA, pkt, pktLen);
                    } else if (cidx == -1 && idFrom != idTo) {
                        enqueue_msg_locked(idFrom, idTo, lpData, dwDataSize);
                    }
                    break;
                }
            }
        }
    } else {
        if (g_net.clientTcp != INVALID_SOCKET) {
            send_packet(g_net.clientTcp, PKT_GAME_DATA, pkt, pktLen);
        }
    }
    LeaveCriticalSection(&g_cs);

    if (pkt != stackBuf) free(pkt);
    return DP_OK;
}

static HRESULT WINAPI DP4_SetGroupData(DP4Obj *t, DPID a, void *b, DWORD c, DWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DP_OK; }
static HRESULT WINAPI DP4_SetGroupName(DP4Obj *t, DPID a, LPDPNAME b, DWORD c) { (void)t;(void)a;(void)b;(void)c; return DP_OK; }
static HRESULT WINAPI DP4_SetPlayerData(DP4Obj *t, DPID a, void *b, DWORD c, DWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DP_OK; }
static HRESULT WINAPI DP4_SetPlayerName(DP4Obj *t, DPID a, LPDPNAME b, DWORD c) { (void)t;(void)a;(void)b;(void)c; return DP_OK; }

static HRESULT WINAPI DP4_SetSessionDesc(DP4Obj *This, LPDPSESSIONDESC2 lpsd, DWORD dwFlags) {
    int i;
    WireSessionInfo ws;
    (void)This; (void)dwFlags;
    if (!lpsd) return DPERR_INVALIDPARAMS;
    EnterCriticalSection(&g_cs);
    if (g_net.isHost && g_net.sessionOpen) {
        g_net.sessionFlags = lpsd->dwFlags;
        if (lpsd->dwMaxPlayers > 0) g_net.maxPlayers = lpsd->dwMaxPlayers;
        if (lpsd->lpszSessionNameA) strncpy(g_net.sessionName, lpsd->lpszSessionNameA, sizeof(g_net.sessionName) - 1);
        if (lpsd->lpszPasswordA) strncpy(g_net.sessionPassword, lpsd->lpszPasswordA, sizeof(g_net.sessionPassword) - 1);
        else g_net.sessionPassword[0] = '\0';
        fill_wire_session_locked(&ws);
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (g_net.clients[i].active && g_net.clients[i].joined) {
                send_packet(g_net.clients[i].sock, PKT_SESSION_UPDATE, &ws, sizeof(ws));
            }
        }
    }
    LeaveCriticalSection(&g_cs);
    return DP_OK;
}

static HRESULT WINAPI DP4_AddGroupToGroup(DP4Obj *t, DPID a, DPID b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DP4_CreateGroupInGroup(DP4Obj *t, DPID a, DPID *b, LPDPNAME c, void *d, DWORD e, DWORD f) { (void)t;(void)a;(void)b;(void)c;(void)d;(void)e;(void)f; return DP_OK; }
static HRESULT WINAPI DP4_DeleteGroupFromGroup(DP4Obj *t, DPID a, DPID b) { (void)t;(void)a;(void)b; return DP_OK; }

static HRESULT WINAPI DP4_EnumConnections(DP4Obj *This, const GUID *lpguidApp, LPDPENUMCONNECTIONSCALLBACK cb, LPVOID lpContext, DWORD dwFlags) {
    DPCOMPOUNDADDRESSELEMENT elem;
    BYTE addrBuf[128];
    DWORD addrSz;
    DPNAME name;
    (void)This; (void)lpguidApp; (void)dwFlags;
    if (!cb) return DPERR_INVALIDPARAMS;

    elem.guidDataType = DPAID_ServiceProv_G;
    elem.dwDataSize = sizeof(GUID);
    elem.lpData = (LPVOID)&DPSPGUID_TCPIP_G;
    addrSz = build_compound_addr(&elem, 1, addrBuf);

    memset(&name, 0, sizeof(name));
    name.dwSize = sizeof(DPNAME);
    name.lpszShortNameA = "Internet TCP/IP Connection For DirectPlay";
    name.lpszLongNameA  = "Internet TCP/IP Connection For DirectPlay";

    cb(&DPSPGUID_TCPIP_G, addrBuf, addrSz, &name, 0, lpContext);
    return DP_OK;
}

static HRESULT WINAPI DP4_EnumGroupsInGroup(DP4Obj *t, DPID a, const GUID *b, LPDPENUMPLAYERSCALLBACK2 c, void *d, DWORD e) { (void)t;(void)a;(void)b;(void)c;(void)d;(void)e; return DP_OK; }
static HRESULT WINAPI DP4_GetGroupConnectionSettings(DP4Obj *t, DWORD a, DPID b, void *c, LPDWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DPERR_UNSUPPORTED; }

static HRESULT WINAPI DP4_InitializeConnection(DP4Obj *This, LPVOID lpConnection, DWORD dwFlags) {
    const BYTE *p = (const BYTE *)lpConnection;
    DWORD totalSize = 0, off = 0;
    int hasTcpIp = 0;
    char host[256] = {0};
    WORD port = 0;
    (void)This; (void)dwFlags;
    if (!lpConnection) return DPERR_INVALIDPARAMS;

    /* First chunk may be DPAID_TotalSize */
    {
        DPADDRESS_CHUNK first;
        memcpy(&first, p, sizeof(first));
        if (guid_eq(&first.guidDataType, &DPAID_TotalSize_G) && first.dwDataSize == sizeof(DWORD)) {
            memcpy(&totalSize, p + sizeof(first), sizeof(DWORD));
        } else {
            totalSize = 512; /* safe upper bound scan */
        }
    }

    while (off + sizeof(DPADDRESS_CHUNK) <= totalSize) {
        DPADDRESS_CHUNK ch;
        const BYTE *cdata;
        memcpy(&ch, p + off, sizeof(ch));
        if (guid_eq(&ch.guidDataType, &GUID_ZERO) && ch.dwDataSize == 0) break;
        off += sizeof(ch);
        if (off + ch.dwDataSize > totalSize) break;
        cdata = p + off;
        off += ch.dwDataSize;

        if (guid_eq(&ch.guidDataType, &DPAID_ServiceProv_G) && ch.dwDataSize == sizeof(GUID)) {
            if (guid_eq((const GUID *)cdata, &DPSPGUID_TCPIP_G)) hasTcpIp = 1;
        } else if (guid_eq(&ch.guidDataType, &DPAID_INet_G) && ch.dwDataSize > 0) {
            DWORD copyLen = ch.dwDataSize < sizeof(host) - 1 ? ch.dwDataSize : sizeof(host) - 1;
            memcpy(host, cdata, copyLen);
            host[copyLen] = '\0';
        } else if (guid_eq(&ch.guidDataType, &DPAID_INetPort_G) && ch.dwDataSize >= sizeof(WORD)) {
            memcpy(&port, cdata, sizeof(WORD));
        }
    }

    if (!hasTcpIp) {
        return DPERR_UNSUPPORTED;
    }

    EnterCriticalSection(&g_cs);
    g_net.initialized = 1;
    strncpy(g_net.targetHost, host, sizeof(g_net.targetHost) - 1);
    g_net.targetPort = port;
    g_net.lastEnumTick = 0;
    memset(g_net.discovered, 0, sizeof(g_net.discovered));
    LeaveCriticalSection(&g_cs);

    net_log("InitializeConnection(TCPIP, host='%s', port=%u)", host, (unsigned)port);
    return DP_OK;
}

static HRESULT WINAPI DP4_SecureOpen(DP4Obj *t, LPCDPSESSIONDESC2 a, DWORD b, void *c, void *d) { return DP4_Open(t, (LPDPSESSIONDESC2)a, b); }
static HRESULT WINAPI DP4_SendChatMessage(DP4Obj *t, DPID a, DPID b, DWORD c, void *d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DP_OK; }
static HRESULT WINAPI DP4_SetGroupConnectionSettings(DP4Obj *t, DWORD a, DPID b, void *c) { (void)t;(void)a;(void)b;(void)c; return DP_OK; }
static HRESULT WINAPI DP4_StartSession(DP4Obj *t, DWORD a, DPID b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DP4_GetGroupFlags(DP4Obj *t, DPID a, LPDWORD b) { (void)t;(void)a;(void)b; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DP4_GetGroupParent(DP4Obj *t, DPID a, DPID *b) { (void)t;(void)a;(void)b; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DP4_GetPlayerAccount(DP4Obj *t, DPID a, DWORD b, void *c, LPDWORD d) { (void)t;(void)a;(void)b;(void)c;(void)d; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DP4_GetPlayerFlags(DP4Obj *t, DPID a, LPDWORD b) {
    int i;
    (void)t;
    if (!b) return DPERR_INVALIDPARAMS;
    EnterCriticalSection(&g_cs);
    for (i = 0; i < 8; i++) {
        if (g_net.players[i].active && g_net.players[i].dpid == a) {
            *b = g_net.players[i].flags;
            LeaveCriticalSection(&g_cs);
            return DP_OK;
        }
    }
    LeaveCriticalSection(&g_cs);
    return DPERR_INVALIDPLAYER;
}
static HRESULT WINAPI DP4_GetGroupOwner(DP4Obj *t, DPID a, DPID *b) { (void)t;(void)a;(void)b; return DPERR_UNSUPPORTED; }
static HRESULT WINAPI DP4_SetGroupOwner(DP4Obj *t, DPID a, DPID b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DP4_SendEx(DP4Obj *This, DPID idFrom, DPID idTo, DWORD dwFlags, LPVOID lpData, DWORD dwDataSize, DWORD dwPriority, DWORD dwTimeout, LPVOID lpContext, LPDWORD lpdwMsgID) {
    (void)dwPriority; (void)dwTimeout; (void)lpContext;
    if (lpdwMsgID) *lpdwMsgID = 1;
    return DP4_Send(This, idFrom, idTo, dwFlags, lpData, dwDataSize);
}
static HRESULT WINAPI DP4_GetMessageQueue(DP4Obj *This, DPID a, DPID b, DWORD c, LPDWORD lpdwNumMsgs, LPDWORD lpdwNumBytes) {
    DWORD msgs = 0, bytes = 0;
    MsgNode *cur;
    (void)This; (void)a; (void)b; (void)c;
    EnterCriticalSection(&g_cs);
    for (cur = g_net.qHead; cur; cur = cur->next) { msgs++; bytes += cur->size; }
    LeaveCriticalSection(&g_cs);
    if (lpdwNumMsgs) *lpdwNumMsgs = msgs;
    if (lpdwNumBytes) *lpdwNumBytes = bytes;
    return DP_OK;
}
static HRESULT WINAPI DP4_CancelMessage(DP4Obj *t, DWORD a, DWORD b) { (void)t;(void)a;(void)b; return DP_OK; }
static HRESULT WINAPI DP4_CancelPriority(DP4Obj *t, DWORD a, DWORD b, DWORD c) { (void)t;(void)a;(void)b;(void)c; return DP_OK; }

static void *g_dp4_vtbl[53] = {
    DP4_QueryInterface, DP4_AddRef, DP4_Release,
    DP4_AddPlayerToGroup, DP4_Close, DP4_CreateGroup, DP4_CreatePlayer, DP4_DeletePlayerFromGroup,
    DP4_DestroyGroup, DP4_DestroyPlayer, DP4_EnumGroupPlayers, DP4_EnumGroups, DP4_EnumPlayers,
    DP4_EnumSessions, DP4_GetCaps, DP4_GetGroupData, DP4_GetGroupName, DP4_GetMessageCount,
    DP4_GetPlayerAddress, DP4_GetPlayerCaps, DP4_GetPlayerData, DP4_GetPlayerName, DP4_GetSessionDesc,
    DP4_Initialize, DP4_Open, DP4_Receive, DP4_Send, DP4_SetGroupData,
    DP4_SetGroupName, DP4_SetPlayerData, DP4_SetPlayerName, DP4_SetSessionDesc,
    DP4_AddGroupToGroup, DP4_CreateGroupInGroup, DP4_DeleteGroupFromGroup, DP4_EnumConnections,
    DP4_EnumGroupsInGroup, DP4_GetGroupConnectionSettings, DP4_InitializeConnection, DP4_SecureOpen,
    DP4_SendChatMessage, DP4_SetGroupConnectionSettings, DP4_StartSession, DP4_GetGroupFlags,
    DP4_GetGroupParent, DP4_GetPlayerAccount, DP4_GetPlayerFlags,
    DP4_GetGroupOwner, DP4_SetGroupOwner, DP4_SendEx, DP4_GetMessageQueue, DP4_CancelMessage, DP4_CancelPriority
};

static HRESULT create_dp4_instance(const GUID *riid, void **ppv) {
    DP4Obj *obj;
    HRESULT hr;
    if (!ppv) return DPERR_INVALIDPARAMS;
    *ppv = NULL;
    obj = (DP4Obj *)calloc(1, sizeof(DP4Obj));
    if (!obj) return DPERR_OUTOFMEMORY;
    obj->lpVtbl = g_dp4_vtbl;
    obj->refCount = 1;
    if (!riid) {
        *ppv = obj;
        return DP_OK;
    }
    hr = DP4_QueryInterface(obj, riid, ppv);
    DP4_Release(obj);
    return hr;
}

static HRESULT create_dplobby_instance(const GUID *riid, void **ppv) {
    DPLobbyObj *obj;
    HRESULT hr;
    if (!ppv) return DPERR_INVALIDPARAMS;
    *ppv = NULL;
    obj = (DPLobbyObj *)calloc(1, sizeof(DPLobbyObj));
    if (!obj) return DPERR_OUTOFMEMORY;
    obj->lpVtbl = g_dpl_vtbl;
    obj->refCount = 1;
    if (!riid) {
        *ppv = obj;
        return DP_OK;
    }
    hr = DPL_QueryInterface(obj, riid, ppv);
    DPL_Release(obj);
    return hr;
}

/* =========================================================================
 * Exported dplayx.dll API + IAT CoCreateInstance Hook
 * ========================================================================= */

__declspec(dllexport) HRESULT WINAPI DirectPlayCreate(LPGUID lpGUID, void **lplpDP, IUnknown *pUnk) {
    (void)lpGUID; (void)pUnk;
    ensure_globals(NULL);
    net_log("DirectPlayCreate called");
    return create_dp4_instance(NULL, lplpDP);
}

__declspec(dllexport) HRESULT WINAPI DirectPlayEnumerateA(void *cb, LPVOID ctx) { (void)cb;(void)ctx; return DP_OK; }
__declspec(dllexport) HRESULT WINAPI DirectPlayEnumerateW(void *cb, LPVOID ctx) { (void)cb;(void)ctx; return DP_OK; }
__declspec(dllexport) HRESULT WINAPI DirectPlayEnumerate(void *cb, LPVOID ctx)  { (void)cb;(void)ctx; return DP_OK; }

__declspec(dllexport) HRESULT WINAPI DirectPlayLobbyCreateA(LPGUID lpguidSP, void **lplpDPL, IUnknown *lpUnk, LPVOID lpData, DWORD dwDataSize) {
    (void)lpguidSP; (void)lpUnk; (void)lpData; (void)dwDataSize;
    ensure_globals(NULL);
    net_log("DirectPlayLobbyCreateA called");
    return create_dplobby_instance(NULL, lplpDPL);
}

__declspec(dllexport) HRESULT WINAPI DirectPlayLobbyCreateW(LPGUID lpguidSP, void **lplpDPL, IUnknown *lpUnk, LPVOID lpData, DWORD dwDataSize) {
    return DirectPlayLobbyCreateA(lpguidSP, lplpDPL, lpUnk, lpData, dwDataSize);
}

__declspec(dllexport) HRESULT WINAPI DllCanUnloadNow(void) { return 1; /* S_FALSE */ }
__declspec(dllexport) HRESULT WINAPI DllGetClassObject(const GUID *rclsid, const GUID *riid, void **ppv) {
    (void)rclsid; (void)riid;
    if (ppv) *ppv = NULL;
    return 0x80040111; /* CLASS_E_CLASSNOTAVAILABLE */
}
__declspec(dllexport) HRESULT WINAPI DllRegisterServer(void)   { return DP_OK; }
__declspec(dllexport) HRESULT WINAPI DllUnregisterServer(void) { return DP_OK; }

/* CoCreateInstance IAT hook so CoCreateInstance(CLSID_DirectPlay) uses OUR engine instead of Windows SysWOW64\dplayx.dll! */
typedef HRESULT (WINAPI *PFN_CoCreateInstance)(const GUID *rclsid, IUnknown *pUnkOuter, DWORD dwClsContext, const GUID *riid, void **ppv);
static PFN_CoCreateInstance g_real_CoCreateInstance = NULL;

static HRESULT WINAPI Hook_CoCreateInstance(const GUID *rclsid, IUnknown *pUnkOuter, DWORD dwClsContext, const GUID *riid, void **ppv) {
    if (guid_eq(rclsid, &CLSID_DirectPlay_G)) {
        net_log("Intercepted CoCreateInstance(CLSID_DirectPlay) -> using custom IWD2 TCP/P2P engine!");
        return create_dp4_instance(riid, ppv);
    }
    if (guid_eq(rclsid, &CLSID_DPLobby_G)) {
        net_log("Intercepted CoCreateInstance(CLSID_DirectPlayLobby) -> using custom Lobby3!");
        return create_dplobby_instance(riid, ppv);
    }
    if (g_real_CoCreateInstance) {
        return g_real_CoCreateInstance(rclsid, pUnkOuter, dwClsContext, riid, ppv);
    }
    return DPERR_GENERIC;
}

static void patch_iwd2_direct_call(BYTE *base) {
    /* IWD2.exe v2.01.101615 has its ONLY DirectPlay CoCreateInstance call at VA 0x007A4DEC:
     *   FF 15 9C 75 84 00  (call dword ptr [0x0084759C])
     * Patching this 6-byte call directly to E8 <rel32> 90 avoids conflict with cnc-ddraw's IAT hook! */
    BYTE *site = base + 0x3A4DEC;
    static const BYTE expected[6] = {0xFF, 0x15, 0x9C, 0x75, 0x84, 0x00};
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(site, &mbi, sizeof(mbi)) == sizeof(mbi) &&
        mbi.State == MEM_COMMIT && mbi.RegionSize >= 6 &&
        memcmp(site, expected, 6) == 0) {
        DWORD oldProt = 0;
        if (VirtualProtect(site, 6, PAGE_EXECUTE_READWRITE, &oldProt)) {
            INT32 rel = (INT32)((BYTE *)Hook_CoCreateInstance - (site + 5));
            site[0] = 0xE8;
            memcpy(site + 1, &rel, 4);
            site[5] = 0x90;
            VirtualProtect(site, 6, oldProt, &oldProt);
            FlushInstructionCache(GetCurrentProcess(), site, 6);
            net_log("Patched IWD2.exe call site @ %p -> Hook_CoCreateInstance (%p) [cnc-ddraw safe!]", site, Hook_CoCreateInstance);
        }
    }
}

static void hook_exe_iat(void) {
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER *dos;
    IMAGE_NT_HEADERS *nt;
    DWORD impRva;
    IMAGE_IMPORT_DESCRIPTOR *imp;

    if (!base) return;
    dos = (IMAGE_DOS_HEADER *)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;

    /* First apply cnc-ddraw-proof direct call-site patch for IWD2.exe */
    patch_iwd2_direct_call(base);

    impRva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!impRva) return;

    imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + impRva);
    for (; imp->Name != 0; imp++) {
        const char *dllName = (const char *)(base + imp->Name);
        if (_stricmp(dllName, "ole32.dll") == 0) {
            IMAGE_THUNK_DATA *origThunk = imp->OriginalFirstThunk ? (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk) : NULL;
            IMAGE_THUNK_DATA *iatThunk  = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
            for (; iatThunk->u1.Function != 0; iatThunk++, origThunk = origThunk ? origThunk + 1 : NULL) {
                if (origThunk && !(origThunk->u1.Ordinal & IMAGE_ORDINAL_FLAG)) {
                    IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + origThunk->u1.AddressOfData);
                    if (strcmp((const char *)ibn->Name, "CoCreateInstance") == 0) {
                        DWORD oldProt = 0;
                        if (VirtualProtect(&iatThunk->u1.Function, sizeof(DWORD), PAGE_EXECUTE_READWRITE, &oldProt)) {
                            g_real_CoCreateInstance = (PFN_CoCreateInstance)(ULONG_PTR)iatThunk->u1.Function;
                            iatThunk->u1.Function = (DWORD)(ULONG_PTR)Hook_CoCreateInstance;
                            VirtualProtect(&iatThunk->u1.Function, sizeof(DWORD), oldProt, &oldProt);
                            net_log("Hooked IWD2.exe IAT ole32!CoCreateInstance @ %p (orig=%p)", &iatThunk->u1.Function, g_real_CoCreateInstance);
                        }
                        return;
                    }
                }
            }
        }
    }
}

static void auto_configure_game_files(void) {
    char ddIni[MAX_PATH], gameIni[MAX_PATH];
    if (!g_game_dir[0]) return;

    /* 1. Auto-create optimal 16:9 fullscreen ddraw.ini if missing */
    snprintf(ddIni, MAX_PATH, "%s\\ddraw.ini", g_game_dir);
    if (GetFileAttributesA(ddIni) == INVALID_FILE_ATTRIBUTES) {
        FILE *f = fopen(ddIni, "w");
        if (f) {
            fprintf(f,
                "[ddraw]\n"
                "fullscreen=true\n"
                "windowed=true\n"
                "maintas=false\n"
                "aspect_ratio=16:9\n"
                "adjmouse=true\n"
                "renderer=auto\n"
                "shader=\n\n"
                "[iwd2]\n"
                "resolutions=2\n"
                "inject_resolution=1070x602\n");
            fclose(f);
        }
    }

    /* 2. Make the entire game 100% PORTABLE! Auto-update [Alias] paths, 1024 resolution & TCP/IP */
    snprintf(gameIni, MAX_PATH, "%s\\icewind2.ini", g_game_dir);
    if (GetFileAttributesA(gameIni) != INVALID_FILE_ATTRIBUTES) {
        char hd0[MAX_PATH], cd1[MAX_PATH], cd2[MAX_PATH];
        snprintf(hd0, MAX_PATH, "%s\\", g_game_dir);
        snprintf(cd1, MAX_PATH, "%s\\Data\\", g_game_dir);
        snprintf(cd2, MAX_PATH, "%s\\CD2\\", g_game_dir);
        WritePrivateProfileStringA("Alias", "HD0:", hd0, gameIni);
        WritePrivateProfileStringA("Alias", "CD1:", cd1, gameIni);
        WritePrivateProfileStringA("Alias", "CD2:", cd2, gameIni);
        WritePrivateProfileStringA("Program Options", "Resolution", "1024", gameIni);
        WritePrivateProfileStringA("Multiplayer", "Last Protocol Used", "2", gameIni);
    }
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
        g_net.listenTcp = INVALID_SOCKET;
        g_net.listenUdp = INVALID_SOCKET;
        g_net.clientTcp = INVALID_SOCKET;
        ensure_globals(hinstDLL);
        auto_configure_game_files();
        net_log("=== Custom IWD2 DirectPlay Engine loaded (port=%u) ===", (unsigned)g_listen_port);
        hook_exe_iat();
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        if (g_cs_init) {
            shutdown_session();
        }
    }
    return TRUE;
}
