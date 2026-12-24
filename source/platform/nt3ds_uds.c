#include "nt3ds_uds.h"

#include <3ds.h>
#include <stdlib.h>
#include <string.h>

#define NT_WLANCOMM_ID 0x4E543344u /* "NT3D" */
#define NT_CHANNEL 1u
#define NT_SHARED_MEM 0x4000u
#define NT_PASSPHRASE "NT3DS-COOP-LOCAL"

static bool g_ready;
static bool g_host;
static NtUdsState g_state = NT_UDS_IDLE;
static udsBindContext g_bind;
static udsNetworkStruct g_network;
static u32 g_scan_buffer[0x4000 / 4];
static unsigned g_last_result;

static bool ensure_init(void)
{
    Result rc;
    if (g_ready) return true;
    rc = udsInit(NT_SHARED_MEM, NULL);
    if (R_FAILED(rc)) { g_last_result = (unsigned)rc; g_state = NT_UDS_ERROR; return false; }
    g_ready = true;
    return true;
}

static udsNetworkStruct g_room_networks[NT_UDS_MAX_ROOMS];
static size_t g_room_count;

bool nt3ds_uds_host(const char *name)
{
    Result rc;
    if (!ensure_init()) return false;
    udsGenerateDefaultNetworkStruct(&g_network, NT_WLANCOMM_ID, 0, 2); /* two consoles */
    rc = udsCreateNetwork(&g_network, NT_PASSPHRASE, sizeof(NT_PASSPHRASE), &g_bind, NT_CHANNEL, UDS_DEFAULT_RECVBUFSIZE);
    if (R_FAILED(rc)) { g_last_result = (unsigned)rc; g_state = NT_UDS_ERROR; return false; }
    if (name && name[0]) (void)udsSetApplicationData(name, strlen(name) + 1u);
    g_host = true;
    g_state = NT_UDS_HOSTING;
    return true;
}

size_t nt3ds_uds_scan(NtUdsRoom *rooms, size_t max)
{
    udsNetworkScanInfo *networks = NULL;
    size_t total = 0u, count = 0u, i;
    if (!rooms || !ensure_init()) return 0u;
    g_host = false;
    g_state = NT_UDS_SCANNING;
    g_room_count = 0u;
    if (R_FAILED(udsScanBeacons(g_scan_buffer, sizeof(g_scan_buffer), &networks, &total, NT_WLANCOMM_ID, 0, NULL, false))) {
        g_last_result = 1u;
        return 0u;
    }
    for (i = 0u; networks && i < total && count < max && count < NT_UDS_MAX_ROOMS; ++i) {
        char raw[16];
        size_t actual = 0u, k, w = 0u;
        memset(raw, 0, sizeof(raw));
        if (R_FAILED(udsGetNetworkStructApplicationData(&networks[i].network, raw, sizeof(raw) - 1u, &actual)))
            actual = 0u;
        for (k = 0u; k < actual && k < sizeof(rooms[count].name) - 1u; ++k)
            if (raw[k] >= 32 && raw[k] < 127) rooms[count].name[w++] = raw[k];
        rooms[count].name[w] = '\0';
        if (w == 0u) strcpy(rooms[count].name, "?");
        g_room_networks[count] = networks[i].network;
        ++count;
    }
    free(networks);
    g_room_count = count;
    return count;
}

bool nt3ds_uds_join_room(size_t index)
{
    Result rc;
    if (!ensure_init() || index >= g_room_count) return false;
    g_network = g_room_networks[index];
    rc = udsConnectNetwork(&g_network, NT_PASSPHRASE, sizeof(NT_PASSPHRASE), &g_bind,
        UDS_BROADCAST_NETWORKNODEID, UDSCONTYPE_Client, NT_CHANNEL, UDS_DEFAULT_RECVBUFSIZE);
    if (R_FAILED(rc)) { g_last_result = (unsigned)rc; return false; }
    g_host = false;
    g_state = NT_UDS_CONNECTED;
    return true;
}

NtUdsState nt3ds_uds_poll(void)
{
    udsConnectionStatus status;
    if (!g_ready || g_state == NT_UDS_IDLE || g_state == NT_UDS_ERROR || g_state == NT_UDS_SCANNING) return g_state;
    if (R_FAILED(udsGetConnectionStatus(&status))) return g_state;
    if (g_host) g_state = status.total_nodes >= 2u ? NT_UDS_CONNECTED : NT_UDS_HOSTING;
    else if (status.total_nodes < 2u) g_state = NT_UDS_ERROR; /* the host left */
    return g_state;
}

size_t nt3ds_uds_recv(uint8_t *buf, size_t capacity)
{
    size_t actual = 0u;
    u16 source = 0u;
    if (!g_ready || (g_state != NT_UDS_CONNECTED && g_state != NT_UDS_HOSTING) || !buf) return 0u;
    if (R_FAILED(udsPullPacket(&g_bind, buf, capacity, &actual, &source))) return 0u;
    return actual;
}

bool nt3ds_uds_send(const uint8_t *buf, size_t size)
{
    Result rc;
    if (!g_ready || g_state != NT_UDS_CONNECTED || !buf || size == 0u) return false;
    rc = udsSendTo(UDS_BROADCAST_NETWORKNODEID, NT_CHANNEL, UDS_SENDFLAG_Default, buf, size);
    if (UDS_CHECK_SENDTO_FATALERROR(rc)) { g_last_result = (unsigned)rc; return false; }
    return true;
}

void nt3ds_uds_stop(void)
{
    if (!g_ready) return;
    if (g_state == NT_UDS_HOSTING || g_state == NT_UDS_CONNECTED) {
        udsUnbind(&g_bind);
        if (g_host) udsDestroyNetwork(); else udsDisconnectNetwork();
    }
    udsExit();
    g_ready = false;
    g_state = NT_UDS_IDLE;
}

unsigned nt3ds_uds_last_result(void)
{
    return g_last_result;
}
