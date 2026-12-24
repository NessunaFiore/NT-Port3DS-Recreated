#include "nt3ds_cpp.h"
#include <malloc.h>
#include <stdio.h>
#include <string.h>

/* Own driver written from the 3dbrew protocol pages (IR:USER, IRUSER shared memory, Circle Pad Pro).
   A thread connects to the accessory, reads its factory calibration and asks for its inputs. */

#define SHARED_SIZE   0x1000u
#define RECV_PACKETS  160u
#define RECV_DATA     2000u
#define RECV_SIZE     (RECV_DATA + RECV_PACKETS * 8u) /* packet table + data ring */
#define SEND_PACKETS  32u
#define SEND_SIZE     (512u + SEND_PACKETS * 8u)
#define TABLE_OFFSET  0x20u                           /* status header and ring indices come before */
#define STATUS_OFFSET 0x08u                           /* connection status: 2 = connected */
#define COUNT_OFFSET  0x18u                           /* packets waiting */
#define MS            1000000LL

/* On the heap: the block shared with the infrared module must not live in the program image. */
static u8 *g_shared;
/* Where the connection got to, for the settings screen (a photo of it says what failed). */
enum { STAGE_OFF, STAGE_SERVICE, STAGE_MEMORY, STAGE_INIT, STAGE_SEARCH, STAGE_CALIBRATION, STAGE_READING };
static volatile u8 g_stage;
static volatile u32 g_error;
/* For a photo of the settings row: connection events, good packets, damaged ones, calibration found. */
static volatile u32 g_events, g_good, g_bad;
static volatile u8 g_calibrated;
static Handle g_iru, g_block, g_exit;
static Thread g_thread;
static unsigned g_next; /* next entry of the packet table */
static volatile bool g_connected;
static bool g_suspended; /* stopped by nt3ds_cpp_suspend, to be started again */
static volatile u32 g_stick; /* dx in the low half, dy in the high half: one store, never mixed */
static volatile u32 g_keys;

static u32 *ipc(u32 id, int normal, int translate)
{
    u32 *cmd = getThreadCommandBuffer();
    cmd[0] = IPC_MakeHeader(id, normal, translate);
    return cmd;
}

static Result ipc_send(const u32 *cmd)
{
    const Result rc = svcSendSyncRequest(g_iru);
    return R_FAILED(rc) ? rc : (Result)cmd[1];
}

static void ipc_plain(u32 id) /* FinalizeIrnop, ClearReceiveBuffer, ClearSendBuffer, Disconnect */
{
    (void)ipc_send(ipc(id, 0, 0));
}

static void ipc_value(u32 id, u32 value) /* RequireConnection, ReleaseReceivedData */
{
    u32 *cmd = ipc(id, 1, 0);
    cmd[1] = value;
    (void)ipc_send(cmd);
}

static Handle ipc_event(u32 id) /* GetReceiveEvent, GetConnectionStatusEvent */
{
    u32 *cmd = ipc(id, 0, 0);
    return R_FAILED(ipc_send(cmd)) ? 0 : (Handle)cmd[3];
}

static Result ipc_initialize(void) /* InitializeIrnopShared, 115200 baud */
{
    u32 *cmd = ipc(0x18, 6, 2);
    cmd[1] = SHARED_SIZE;
    cmd[2] = RECV_SIZE;
    cmd[3] = RECV_PACKETS;
    cmd[4] = SEND_SIZE;
    cmd[5] = SEND_PACKETS;
    cmd[6] = 4u;
    cmd[7] = 0u;
    cmd[8] = g_block;
    return ipc_send(cmd);
}

static void ipc_transmit(const u8 *data, u32 size)
{
    u32 *cmd = ipc(0x0D, 1, 2);
    cmd[1] = size;
    cmd[2] = IPC_Desc_StaticBuffer(size, 0);
    cmd[3] = (u32)data;
    (void)ipc_send(cmd);
}

static u8 crc8(u8 crc, u8 byte) /* polynomial 0x07 */
{
    int bit;
    crc ^= byte;
    for (bit = 0; bit < 8; ++bit) crc = (u8)(((unsigned)crc << 1) ^ ((crc & 0x80u) ? 0x07u : 0u));
    return crc;
}

/* Takes the oldest waiting packet out of the ring. Returns its payload length, 0 if damaged. */
static u32 take_packet(u8 *out, u32 capacity)
{
    const u8 *entry = g_shared + TABLE_OFFSET + g_next * 8u;
    const u8 *ring = g_shared + TABLE_OFFSET + RECV_PACKETS * 8u;
    u32 offset, size, i, header, length = 0u;
    u8 head[4] = {0u, 0u, 0u, 0u};
    u8 crc = 0u;
    __dmb();
    memcpy(&offset, entry, 4);
    memcpy(&size, entry + 4, 4);
    if (size >= 4u && size <= RECV_DATA) {
        for (i = 0u; i < size; ++i) crc = crc8(crc, ring[(offset + i) % RECV_DATA]);
        for (i = 0u; i < 4u; ++i) head[i] = ring[(offset + i) % RECV_DATA];
        header = (head[2] & 0x40u) ? 4u : 3u;
        length = (head[2] & 0x40u) ? (u32)((head[2] & 0x3Fu) << 8) | head[3] : (u32)(head[2] & 0x3Fu);
        if (crc || header + length + 1u > size || length > capacity) length = 0u;
        for (i = 0u; i < length; ++i) out[i] = ring[(offset + header + i) % RECV_DATA];
    }
    if (length) ++g_good;
    else ++g_bad;
    ipc_value(0x19, 1u);
    g_next = (g_next + 1u) % RECV_PACKETS;
    return length;
}

static u32 waiting_packets(void)
{
    u32 count;
    __dmb();
    memcpy(&count, g_shared + COUNT_OFFSET, 4);
    return count <= RECV_PACKETS ? count : 0u;
}

static bool exit_asked(void)
{
    return R_DESCRIPTION(svcWaitSynchronization(g_exit, 0)) != RD_TIMEOUT;
}

/* Sends a request and keeps the newest answer of the expected kind. Old packets are thrown away first,
   so a pause (Rosalina, sleep) cannot leave the stick reading the past. */
static bool request(Handle received, const u8 *send, u32 send_size, u8 *out, u32 out_size, u8 kind,
    s64 timeout)
{
    u8 packet[80];
    Handle events[2];
    s32 which = 0;
    unsigned attempt;
    events[0] = received;
    events[1] = g_exit;
    while (waiting_packets()) (void)take_packet(packet, sizeof(packet));
    svcClearEvent(received);
    for (attempt = 0u; attempt < 4u && !exit_asked(); ++attempt) {
        bool found = false;
        ipc_transmit(send, send_size);
        if (R_DESCRIPTION(svcWaitSynchronizationN(&which, events, 2, false, timeout)) == RD_TIMEOUT)
            continue;
        if (which == 1) return false;
        while (waiting_packets()) {
            const u32 length = take_packet(packet, sizeof(packet));
            if (length == out_size && packet[0] == kind) {
                memcpy(out, packet, out_size);
                found = true;
            }
        }
        if (found) return true;
    }
    return false;
}

typedef struct { int x, y; float x_scale, y_scale; } Calibration;

/* The accessory keeps several copies of its calibration, 16 bytes each with a CRC. */
static bool read_calibration(Handle received, Calibration *out)
{
    u8 ask[6] = {0x02u, 100u, 0x00u, 0x00u, 0x40u, 0x00u};
    u8 reply[5 + 64];
    unsigned page, block, i;
    for (page = 0u; page < 5u; ++page) {
        const unsigned offset = page ? 0x400u + (page - 1u) * 0x10u : 0u;
        ask[2] = (u8)offset;
        ask[3] = (u8)(offset >> 8);
        if (!request(received, ask, sizeof(ask), reply, sizeof(reply), 0x11u, 100 * MS)) return false;
        for (block = 0u; block < 4u; ++block) {
            const u8 *data = reply + 5 + block * 16u;
            u8 crc = 0u;
            for (i = 0u; i < 15u; ++i) crc = crc8(crc, data[i]);
            if (crc != data[15]) continue;
            out->x = data[1] | ((data[2] & 0x0F) << 8);
            out->y = (data[2] >> 4) | (data[3] << 4);
            memcpy(&out->x_scale, data + 4, 4);
            memcpy(&out->y_scale, data + 8, 4);
            return true;
        }
    }
    return false;
}

static s16 axis(int raw, int centre, float scale)
{
    const float value = (float)(raw - centre) * scale / 8.0f;
    return (s16)(value > 156.0f ? 156 : value < -156.0f ? -156 : (int)value);
}

/* Reads inputs until the accessory stops answering. Without its factory calibration (x < 0) the first
   sample is taken as the centre, so stick and buttons still work. */
static void poll_accessory(Handle received, Calibration calibration)
{
    static const u8 ask[3] = {0x01u, 0x20u, 0x87u}; /* report every 32 ms */
    u8 reply[6];
    while (!exit_asked() && g_shared[STATUS_OFFSET] == 2u &&
        request(received, ask, sizeof(ask), reply, sizeof(reply), 0x10u, 40 * MS)) {
        const int raw_x = reply[1] | ((reply[2] & 0x0F) << 8), raw_y = (reply[2] >> 4) | (reply[3] << 4);
        s16 dx, dy;
        u32 keys = 0u;
        if (calibration.x < 0) {
            calibration.x = raw_x;
            calibration.y = raw_y;
            calibration.x_scale = calibration.y_scale = 1.0f;
        }
        dx = axis(raw_x, calibration.x, calibration.x_scale);
        dy = axis(raw_y, calibration.y, calibration.y_scale);
        g_connected = true; /* green only once inputs really arrive */
        g_stage = STAGE_READING;
        if (!(reply[4] & 0x20u)) keys |= KEY_ZL; /* the three buttons read 0 while pressed */
        if (!(reply[4] & 0x40u)) keys |= KEY_ZR;
        if (!(reply[4] & 0x80u)) keys |= KEY_R;
        g_stick = ((u32)(u16)dy << 16) | (u16)dx;
        g_keys = keys;
    }
}

static void cpp_thread(void *unused)
{
    (void)unused;
    while (!exit_asked()) {
        Handle status = 0, received = 0;
        const Result initialized = ipc_initialize();
        if (R_FAILED(initialized)) {
            g_stage = STAGE_INIT;
            g_error = (u32)initialized;
        } else {
            Handle events[2];
            unsigned attempt;
            g_next = 0u;
            g_stage = STAGE_SEARCH;
            status = ipc_event(0x0C);
            received = ipc_event(0x0A);
            events[0] = status;
            events[1] = g_exit;
            for (attempt = 0u; status && received && attempt < 4u && !exit_asked(); ++attempt) {
                s32 which = 0;
                ipc_value(0x06, 1u);
                if (R_DESCRIPTION(svcWaitSynchronizationN(&which, events, 2, false, 14 * MS)) != RD_TIMEOUT &&
                    which == 0) {
                    /* The event can come a moment before the status says connected: asking is the real test. */
                    Calibration calibration;
                    ++g_events;
                    g_stage = STAGE_CALIBRATION;
                    g_calibrated = read_calibration(received, &calibration) ? 1u : 0u;
                    if (!g_calibrated) calibration.x = -1;
                    poll_accessory(received, calibration);
                    break;
                }
                ipc_plain(0x09);
            }
            g_connected = false;
            g_stick = 0u;
            g_keys = 0u;
            ipc_plain(0x09);
            ipc_plain(0x03);
            ipc_plain(0x04);
            ipc_plain(0x02);
            if (status) svcCloseHandle(status);
            if (received) svcCloseHandle(received);
        }
        (void)svcWaitSynchronization(g_exit, 1000 * MS); /* sticky: stays set for the loop test */
    }
}

bool nt3ds_cpp_start(void)
{
    if (g_thread) return true;
    Result rc = srvGetServiceHandle(&g_iru, "ir:USER");
    if (R_FAILED(rc)) {
        g_stage = STAGE_SERVICE;
        g_error = (u32)rc;
        return false;
    }
    if (!g_shared) g_shared = (u8 *)memalign(0x1000, SHARED_SIZE); /* kept for the whole run */
    if (g_shared) memset(g_shared, 0, SHARED_SIZE);
    rc = g_shared ?
        svcCreateMemoryBlock(&g_block, (u32)g_shared, SHARED_SIZE, MEMPERM_READ, MEMPERM_READWRITE) : -1;
    if (R_FAILED(rc)) {
        g_stage = STAGE_MEMORY;
        g_error = (u32)rc;
        svcCloseHandle(g_iru);
        return false;
    }
    if (R_SUCCEEDED(svcCreateEvent(&g_exit, RESET_STICKY))) {
        g_thread = threadCreate(cpp_thread, NULL, 0x1000, 0x28, -2, false);
        if (g_thread) return true;
        svcCloseHandle(g_exit);
    }
    svcCloseHandle(g_block);
    svcCloseHandle(g_iru);
    return false;
}

void nt3ds_cpp_stop(void)
{
    if (!g_thread) return;
    svcSignalEvent(g_exit);
    threadJoin(g_thread, U64_MAX);
    threadFree(g_thread);
    g_thread = NULL;
    svcCloseHandle(g_exit);
    svcCloseHandle(g_block);
    svcCloseHandle(g_iru);
}

void nt3ds_cpp_suspend(void)
{
    if (!g_thread) return;
    nt3ds_cpp_stop(); /* disconnects and finalizes ir:USER */
    g_suspended = true;
}

void nt3ds_cpp_resume(void)
{
    if (!g_suspended) return;
    g_suspended = false;
    (void)nt3ds_cpp_start();
}

bool nt3ds_cpp_connected(void) { return g_connected; }

void nt3ds_cpp_status(char *out, size_t size)
{
    (void)snprintf(out, size, "%u-%lX E%lu B%lu M%lu C%u", (unsigned)g_stage, (unsigned long)g_error,
        (unsigned long)g_events, (unsigned long)g_good, (unsigned long)g_bad, (unsigned)g_calibrated);
}

void nt3ds_cpp_read(circlePosition *stick, u32 *keys)
{
    const u32 packed = g_stick;
    stick->dx = (s16)(packed & 0xFFFFu);
    stick->dy = (s16)(packed >> 16);
    *keys = g_keys;
}

void nt3ds_cpp_calibration_applet(void)
{
    static struct { s32 head[16]; bool recalibrated; s32 tail[15]; } setup;
    const bool running = g_thread != NULL;
    if (running) nt3ds_cpp_stop(); /* the applet needs the infrared port */
    memset(&setup, 0, sizeof(setup));
    setup.head[0] = 1;
    setup.head[10] = -1;
    aptLaunchLibraryApplet(APPID_EXTRAPAD, &setup, sizeof(setup), 0);
    if (running) (void)nt3ds_cpp_start();
}
