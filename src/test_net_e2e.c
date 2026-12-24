#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct IUnknown IUnknown;
HRESULT WINAPI CoInitialize(LPVOID pvReserved);
void    WINAPI CoUninitialize(void);
HRESULT WINAPI CoCreateInstance(const GUID *rclsid, IUnknown *pUnkOuter, DWORD dwClsContext, const GUID *riid, void **ppv);

/* Imported from our custom dplayx.dll! */
HRESULT WINAPI DirectPlayLobbyCreateA(LPGUID lpguidSP, void **lplpDPL, IUnknown *lpUnk, LPVOID lpData, DWORD dwDataSize);

static const GUID CLSID_DirectPlay_G  = {0xd1eb6d20,0x8923,0x11d0,{0x9d,0x97,0x00,0xa0,0xc9,0x0a,0x43,0xcb}};
static const GUID IID_IDirectPlay4A_G = {0x0ab1c531,0x4745,0x11d1,{0xa7,0xa1,0x00,0x00,0xf8,0x03,0xab,0xfc}};
static const GUID IID_IDPLobby3A_G    = {0x2db72491,0x652c,0x11d1,{0xa7,0xa8,0x00,0x00,0xf8,0x03,0xab,0xfc}};
static const GUID DPSPGUID_TCPIP_G    = {0x36e95ee0,0x8577,0x11cf,{0x96,0x0c,0x00,0x80,0xc7,0x53,0x4e,0x82}};
static const GUID DPAID_ServiceProv_G = {0x07d916c0,0xe0af,0x11cf,{0x9c,0x4e,0x00,0xa0,0xc9,0x05,0x42,0x5e}};
static const GUID DPAID_INet_G        = {0xc4a54da0,0xe0af,0x11cf,{0x9c,0x4e,0x00,0xa0,0xc9,0x05,0x42,0x5e}};
static const GUID APP_GUID            = {0x11223344,0x5566,0x7788,{0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff,0x01}};

#pragma pack(push, 1)
typedef struct {
    DWORD dwSize; DWORD dwFlags; LPSTR sName; LPSTR lName;
} DPNAME;
typedef struct {
    DWORD dwSize; DWORD dwFlags; GUID guidInst; GUID guidApp;
    DWORD maxP; DWORD curP; LPSTR sessName; LPSTR pass;
    DWORD r1, r2, u1, u2, u3, u4;
} DPSESSIONDESC2;
typedef struct {
    GUID guidType; DWORD dataSize; LPVOID data;
} DPCOMPOUNDADDRESSELEMENT;
#pragma pack(pop)

/* Exact vtable call helpers matching IWD2.exe assembly offsets! */
typedef HRESULT (WINAPI *VFN0)(void*);
typedef HRESULT (WINAPI *VFN1)(void*,void*);
typedef HRESULT (WINAPI *VFN2)(void*,void*,void*);
typedef HRESULT (WINAPI *VFN3)(void*,void*,void*,void*);
typedef HRESULT (WINAPI *VFN4)(void*,void*,void*,void*,void*);
typedef HRESULT (WINAPI *VFN5)(void*,void*,void*,void*,void*,void*);
typedef HRESULT (WINAPI *VFN6)(void*,void*,void*,void*,void*,void*,void*);

#define VTBL_SLOT(obj, off)             ((*(void***)(obj))[(off)/4])
#define CALL_V0(obj, off)               (((VFN0)VTBL_SLOT(obj, off))(obj))
#define CALL_V1(obj, off, a)            (((VFN1)VTBL_SLOT(obj, off))(obj,(void*)(ULONG_PTR)(a)))
#define CALL_V2(obj, off, a, b)         (((VFN2)VTBL_SLOT(obj, off))(obj,(void*)(ULONG_PTR)(a),(void*)(ULONG_PTR)(b)))
#define CALL_V3(obj, off, a, b, c)      (((VFN3)VTBL_SLOT(obj, off))(obj,(void*)(ULONG_PTR)(a),(void*)(ULONG_PTR)(b),(void*)(ULONG_PTR)(c)))
#define CALL_V4(obj, off, a, b, c, d)   (((VFN4)VTBL_SLOT(obj, off))(obj,(void*)(ULONG_PTR)(a),(void*)(ULONG_PTR)(b),(void*)(ULONG_PTR)(c),(void*)(ULONG_PTR)(d)))
#define CALL_V5(obj, off, a, b, c, d, e) (((VFN5)VTBL_SLOT(obj, off))(obj,(void*)(ULONG_PTR)(a),(void*)(ULONG_PTR)(b),(void*)(ULONG_PTR)(c),(void*)(ULONG_PTR)(d),(void*)(ULONG_PTR)(e)))
#define CALL_V6(obj, off, a, b, c, d, e, f) (((VFN6)VTBL_SLOT(obj, off))(obj,(void*)(ULONG_PTR)(a),(void*)(ULONG_PTR)(b),(void*)(ULONG_PTR)(c),(void*)(ULONG_PTR)(d),(void*)(ULONG_PTR)(e),(void*)(ULONG_PTR)(f)))

static GUID g_found_session;
static int  g_found_count = 0;

static BOOL WINAPI on_enum_session(const DPSESSIONDESC2 *sd, DWORD *to, DWORD flags, void *ctx) {
    (void)to; (void)ctx;
    if (flags & 1) return FALSE;
    printf("[CLIENT] Discovered session '%s' (players %u/%u)\n", sd->sessName, (unsigned)sd->curP, (unsigned)sd->maxP);
    g_found_session = sd->guidInst;
    g_found_count++;
    return TRUE;
}

static BOOL WINAPI on_enum_addr(const GUID *g, DWORD sz, const void *data, void *ctx) {
    (void)sz; (void)ctx;
    if (memcmp(g, &DPAID_INet_G, 16) == 0) {
        printf("[HOST] GetPlayerAddress(1) reported IP: %s\n", (const char *)data);
    }
    return TRUE;
}

static BOOL WINAPI on_enum_players(DWORD dpid, DWORD ptype, const DPNAME *nm, DWORD flags, void *ctx) {
    (void)ctx;
    printf("[CLIENT] EnumPlayers: DPID=%u type=%u name='%s' flags=0x%X\n", (unsigned)dpid, (unsigned)ptype, nm->sName, (unsigned)flags);
    return TRUE;
}

int main(int argc, char **argv) {
    void *lobby1 = NULL, *lobby3 = NULL, *dp4 = NULL;
    HRESULT hr;
    DPCOMPOUNDADDRESSELEMENT elems[2];
    BYTE addrBuf[256];
    DWORD addrSz = 0;
    int isHost = (argc > 1 && strcmp(argv[1], "host") == 0);

    CoInitialize(NULL);

    /* 1. Create Lobby via DPLAYX.dll export + QueryInterface(0x00) */
    hr = DirectPlayLobbyCreateA(NULL, &lobby1, NULL, NULL, 0);
    if (hr != 0 || !lobby1) { printf("FAIL DirectPlayLobbyCreateA: 0x%X\n", (unsigned)hr); return 1; }
    hr = CALL_V2(lobby1, 0x00, &IID_IDPLobby3A_G, &lobby3);
    CALL_V0(lobby1, 0x08);
    if (hr != 0 || !lobby3) { printf("FAIL QI Lobby3: 0x%X\n", (unsigned)hr); return 1; }

    /* 2. Create DP4 via hooked ole32!CoCreateInstance (just like IWD2.exe @ 0x007A4DEC!) */
    hr = CoCreateInstance(&CLSID_DirectPlay_G, NULL, 1, &IID_IDirectPlay4A_G, &dp4);
    if (hr != 0 || !dp4) { printf("FAIL CoCreateInstance(DP4): 0x%X\n", (unsigned)hr); return 1; }

    /* 3. Build compound address (blank IP "" for auto-discovery!) via CreateCompoundAddress (+0x38) */
    elems[0].guidType = DPAID_ServiceProv_G; elems[0].dataSize = 16; elems[0].data = (void*)&DPSPGUID_TCPIP_G;
    elems[1].guidType = DPAID_INet_G;        elems[1].dataSize = 1;  elems[1].data = "";
    hr = CALL_V4(lobby3, 0x38, elems, 2, NULL, &addrSz);
    if (hr != (HRESULT)0x8877001E) { printf("FAIL CreateCompoundAddress size query: 0x%X\n", (unsigned)hr); return 1; }
    hr = CALL_V4(lobby3, 0x38, elems, 2, addrBuf, &addrSz);
    if (hr != 0) { printf("FAIL CreateCompoundAddress fill: 0x%X\n", (unsigned)hr); return 1; }

    /* 4. InitializeConnection (+0x98) */
    hr = CALL_V2(dp4, 0x98, addrBuf, 0);
    if (hr != 0) { printf("FAIL InitializeConnection: 0x%X\n", (unsigned)hr); return 1; }

    if (isHost) {
        DPSESSIONDESC2 sd;
        DPNAME pn;
        DWORD hostId = 0, pAddrSz = 0;
        BYTE pAddr[256];
        HANDLE hEvt = CreateEventA(NULL, FALSE, FALSE, NULL);
        int gotCreateSys = 0, gotData = 0, gotDestroySys = 0;
        DWORD start = GetTickCount();

        memset(&sd, 0, sizeof(sd));
        sd.dwSize = sizeof(sd);
        sd.guidApp = APP_GUID;
        sd.maxP = 6;
        sd.sessName = "IWD2 Co-Op Test";

        hr = CALL_V2(dp4, 0x60, &sd, 2 /* DPOPEN_CREATE */);
        if (hr != 0) { printf("[HOST] FAIL Open(CREATE): 0x%X\n", (unsigned)hr); return 1; }

        memset(&pn, 0, sizeof(pn));
        pn.dwSize = sizeof(pn);
        pn.sName = "HostHero";
        pn.lName = "HostHero";
        hr = CALL_V6(dp4, 0x18, &hostId, &pn, hEvt, NULL, 0, 0x100 /* DPPLAYER_SERVERPLAYER */);
        if (hr != 0 || hostId != 1) { printf("[HOST] FAIL CreatePlayer: hr=0x%X id=%u\n", (unsigned)hr, (unsigned)hostId); return 1; }

        /* Verify GetPlayerAddress(1) (+0x48) + EnumAddress (+0x14) */
        hr = CALL_V3(dp4, 0x48, 1, NULL, &pAddrSz);
        if (hr == (HRESULT)0x8877001E) {
            CALL_V3(dp4, 0x48, 1, pAddr, &pAddrSz);
            CALL_V4(lobby3, 0x14, on_enum_addr, pAddr, pAddrSz, NULL);
        }

        printf("[HOST] Ready and waiting for client...\n");
        fflush(stdout);

        while ((GetTickCount() - start) < 8000 && !(gotCreateSys && gotData && gotDestroySys)) {
            DWORD from = 0, to = 0, sz = 16;
            BYTE *buf = (BYTE *)malloc(sz);
            hr = CALL_V5(dp4, 0x64, &from, &to, 0, buf, &sz);
            if (hr == (HRESULT)0x8877001E) {
                free(buf);
                buf = (BYTE *)malloc(sz);
                hr = CALL_V5(dp4, 0x64, &from, &to, 0, buf, &sz);
            }
            if (hr == 0) {
                if (from == 0) {
                    DWORD sysType = *(DWORD *)buf;
                    if (sysType == 3) {
                        DWORD dpid = *(DWORD *)(buf + 0x08);
                        char *sn = *(char **)(buf + 0x20); /* Exact IWD2.exe offset +0x20! */
                        printf("[HOST] SYSMSG CREATEPLAYER: dpid=%u name='%s'\n", (unsigned)dpid, sn);
                        gotCreateSys = 1;
                    } else if (sysType == 5) {
                        DWORD dpid = *(DWORD *)(buf + 0x08);
                        char *sn = *(char **)(buf + 0x24); /* Exact IWD2.exe offset +0x24! */
                        printf("[HOST] SYSMSG DESTROYPLAYER: dpid=%u name='%s'\n", (unsigned)dpid, sn);
                        gotDestroySys = 1;
                    }
                } else {
                    printf("[HOST] GAME PACKET from=%u to=%u len=%u msg='%s'\n", (unsigned)from, (unsigned)to, (unsigned)sz, (char *)buf);
                    gotData = 1;
                    /* Reply back to ALLPLAYERS (0) */
                    {
                        const char *reply = "SYNC_PARTY_STATE_OK_FROM_HOST";
                        CALL_V5(dp4, 0x68, 1, 0, 0, (void*)reply, (DWORD)strlen(reply) + 1);
                    }
                }
            }
            free(buf);
            if (hr != 0) Sleep(15);
        }

        CALL_V0(dp4, 0x10); /* Close */
        printf("[HOST] Result: create=%d data=%d destroy=%d\n", gotCreateSys, gotData, gotDestroySys);
        return (gotCreateSys && gotData && gotDestroySys) ? 0 : 2;
    } else {
        DPSESSIONDESC2 sd;
        DPNAME pn;
        DWORD clientId = 0;
        const char *hello = "HELLO_FROM_FRIEND_MAGE_PACKET";
        int gotReply = 0;
        DWORD start;

        Sleep(400); /* Let host start listening */
        memset(&sd, 0, sizeof(sd));
        sd.dwSize = sizeof(sd);
        sd.guidApp = APP_GUID;

        /* EnumSessions (+0x34) with blank IP -> UDP Auto-Discovery! */
        hr = CALL_V5(dp4, 0x34, &sd, 1000, on_enum_session, NULL, 0);
        if (hr != 0 || g_found_count == 0) { printf("[CLIENT] FAIL EnumSessions found=%d hr=0x%X\n", g_found_count, (unsigned)hr); return 1; }

        sd.guidInst = g_found_session;
        hr = CALL_V2(dp4, 0x60, &sd, 1 /* DPOPEN_JOIN */);
        if (hr != 0) { printf("[CLIENT] FAIL Open(JOIN): 0x%X\n", (unsigned)hr); return 1; }

        /* EnumPlayers (+0x30) */
        CALL_V4(dp4, 0x30, NULL, on_enum_players, NULL, 0);

        memset(&pn, 0, sizeof(pn));
        pn.dwSize = sizeof(pn);
        pn.sName = "FriendMage";
        pn.lName = "FriendMage";
        hr = CALL_V6(dp4, 0x18, &clientId, &pn, NULL, NULL, 0, 0);
        if (hr != 0 || clientId < 2) { printf("[CLIENT] FAIL CreatePlayer: hr=0x%X id=%u\n", (unsigned)hr, (unsigned)clientId); return 1; }
        printf("[CLIENT] Assigned DPID=%u\n", (unsigned)clientId);

        /* Send (+0x68) game packet to ALLPLAYERS (0) */
        CALL_V5(dp4, 0x68, clientId, 0, 0, (void*)hello, (DWORD)strlen(hello) + 1);

        start = GetTickCount();
        while ((GetTickCount() - start) < 4000 && !gotReply) {
            DWORD from = 0, to = 0, sz = 256;
            char buf[256];
            hr = CALL_V5(dp4, 0x64, &from, &to, 0, buf, &sz);
            if (hr == 0 && from == 1) {
                printf("[CLIENT] RECEIVED REPLY from=%u to=%u: '%s'\n", (unsigned)from, (unsigned)to, buf);
                gotReply = 1;
            } else {
                Sleep(15);
            }
        }

        /* DestroyPlayer (+0x24) & Close (+0x10) */
        CALL_V1(dp4, 0x24, clientId);
        Sleep(100);
        CALL_V0(dp4, 0x10);
        return gotReply ? 0 : 3;
    }
}
