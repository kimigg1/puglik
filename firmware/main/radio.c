#include "app.h"
#include "phone.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "services/gatt/ble_svc_gatt.h"
#include "services/gap/ble_svc_gap.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <stdatomic.h>
#include <string.h>

void ble_store_config_init(void);
#define NORDIC(x)                                                                                            \
    BLE_UUID128_DECLARE(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, x, 0x00,     \
                        0x40, 0x6e)
#define HID(x) BLE_UUID16_DECLARE(x)
static atomic_int handle = BLE_HS_CONN_HANDLE_NONE;
static atomic_bool synced, secured, subscribed;
static uint8_t address;
static uint16_t tx, media, mouse, keys;
static uint32_t fast_end;
static atomic_int mode;
static bool fast;
static QueueHandle_t incoming;
typedef struct {
    uint16_t size;
    char data[250];
} packet_t;
static int receive(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctx, void *arg)
{
    if (ctx->op == BLE_GATT_ACCESS_OP_READ_CHR)
        return 0;
    if (!secured || conn != handle || mode != 1)
        return BLE_ATT_ERR_INSUFFICIENT_ENC;
    packet_t packet;
    if (ble_hs_mbuf_to_flat(ctx->om, packet.data, sizeof packet.data, &packet.size))
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    return xQueueSend(incoming, &packet, 0) == pdTRUE ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}
static const uint8_t map[] = {0x05, 0x0c, 0x09, 1,    0xa1, 1,    0x85, 1,    0x15, 0,    0x26, 0xff, 3,
                              0x19, 0,    0x2a, 0xff, 3,    0x75, 16,   0x95, 1,    0x81, 0,    0xc0, 5,
                              1,    9,    2,    0xa1, 1,    0x85, 2,    9,    1,    0xa1, 0,    5,    9,
                              0x19, 1,    0x29, 3,    0x15, 0,    0x25, 1,    0x95, 3,    0x75, 1,    0x81,
                              2,    0x95, 1,    0x75, 5,    0x81, 1,    5,    1,    9,    0x30, 9,    0x31,
                              9,    0x38, 0x15, 0x81, 0x25, 0x7f, 0x75, 8,    0x95, 3,    0x81, 6,    0xc0,
                              0xc0, 5,    1,    9,    6,    0xa1, 1,    0x85, 3,    5,    7,    0x19, 0,
                              0x29, 0x65, 0x15, 0,    0x25, 0x65, 0x75, 8,    0x95, 1,    0x81, 0,    0xc0};
static int hid_read(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctx, void *arg)
{
    uint8_t bytes[4] = {0};
    const uint8_t *ptr = bytes;
    int len = 1;
    switch ((intptr_t)arg) {
    case 1:
    case 2:
        bytes[0] = (uintptr_t)arg;
        bytes[1] = 1;
        len = 2;
        break;
    case 3:
        if (ctx->op == BLE_GATT_ACCESS_OP_READ_DSC) {
            bytes[0] = 3;
            bytes[1] = 1;
            len = 2;
            break;
        }
        ptr = map;
        len = sizeof map;
        break;
    case 4:
        bytes[0] = 0x11;
        bytes[1] = 1;
        bytes[3] = 2;
        len = 4;
        break;
    case 5:
        return 0;
    case 6:
        len = 2;
        break;
    case 7:
        len = 4;
        break;
    }
    return os_mbuf_append(ctx->om, ptr, len) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
}
#define REPORT(id, addr)                                                                                     \
    {                                                                                                        \
        .uuid = HID(0x2a4d), .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC | BLE_GATT_CHR_F_NOTIFY, \
        .val_handle = &addr, .access_cb = hid_read, .arg = (void *)(id + 5),                                 \
        .descriptors = (struct ble_gatt_dsc_def[])                                                           \
        {                                                                                                    \
            {.uuid = HID(0x2908), .att_flags = BLE_ATT_F_READ, .access_cb = hid_read, .arg = (void *)id},    \
                {0}                                                                                          \
        }                                                                                                    \
    }
static const struct ble_gatt_svc_def services[] = {
    {.type = BLE_GATT_SVC_TYPE_PRIMARY,
     .uuid = NORDIC(1),
     .characteristics =
         (struct ble_gatt_chr_def[]){
             {.uuid = NORDIC(2),
              .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC,
              .access_cb = receive},
             {.uuid = NORDIC(3), .flags = BLE_GATT_CHR_F_NOTIFY, .access_cb = receive, .val_handle = &tx},
             {0}}},
    {.type = BLE_GATT_SVC_TYPE_PRIMARY,
     .uuid = HID(0x1812),
     .characteristics =
         (struct ble_gatt_chr_def[]){
             {.uuid = HID(0x2a4b), .flags = BLE_GATT_CHR_F_READ, .access_cb = hid_read, .arg = (void *)3},
             {.uuid = HID(0x2a4a), .flags = BLE_GATT_CHR_F_READ, .access_cb = hid_read, .arg = (void *)4},
             {.uuid = HID(0x2a4c),
              .flags = BLE_GATT_CHR_F_WRITE_NO_RSP,
              .access_cb = hid_read,
              .arg = (void *)5},
             REPORT(1, media),
             REPORT(2, mouse),
             REPORT(3, keys),
             {0}}},
    {0}};
static int events(struct ble_gap_event *ev, void *arg)
{
    if (ev->type == BLE_GAP_EVENT_CONNECT && !ev->connect.status) {
        handle = ev->connect.conn_handle;
        ble_gap_security_initiate(handle);
    } else if (ev->type == BLE_GAP_EVENT_DISCONNECT) {
        subscribed = secured = false;
        handle = BLE_HS_CONN_HANDLE_NONE;
    } else if (ev->type == BLE_GAP_EVENT_ENC_CHANGE) {
        secured = ev->enc_change.status == 0;
    } else if (ev->type == BLE_GAP_EVENT_SUBSCRIBE && ev->subscribe.attr_handle == tx)
        subscribed = ev->subscribe.cur_notify;
    return 0;
}
static void advertise(bool quick)
{
    const char *name = mode == 1 ? "Bangle.js Puglik" : "Puglik Remote";
    ble_svc_gap_device_name_set(name);
    struct ble_hs_adv_fields f = {.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
                                  .name = (const uint8_t *)name,
                                  .name_len = strlen(name),
                                  .name_is_complete = 1};
    const ble_uuid16_t hid = BLE_UUID16_INIT(0x1812);
    const ble_uuid128_t nus = BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3,
                                               0xa3, 0xb5, 1, 0, 0x40, 0x6e);
    if (mode == 2) {
        f.uuids16 = &hid;
        f.num_uuids16 = 1;
        f.uuids16_is_complete = 1;
    }
    struct ble_hs_adv_fields response = {0};
    if (mode == 1) {
        response.uuids128 = &nus;
        response.num_uuids128 = 1;
        response.uuids128_is_complete = 1;
    }
    if (ble_gap_adv_set_fields(&f) || ble_gap_adv_rsp_set_fields(&response))
        return;
    struct ble_gap_adv_params p = {.conn_mode = BLE_GAP_CONN_MODE_UND,
                                   .disc_mode = BLE_GAP_DISC_MODE_GEN,
                                   .itvl_min = quick ? 64 : 1600,
                                   .itvl_max = quick ? 96 : 1760};
    fast = quick;
    ble_gap_adv_start(address, NULL, BLE_HS_FOREVER, &p, events, NULL);
}
static bool notify(uint16_t value, const void *ptr, size_t n)
{
    if (!secured)
        return false;
    struct os_mbuf *buf = ble_hs_mbuf_from_flat(ptr, n);
    return buf && !ble_gatts_notify_custom(handle, value, buf);
}
static bool transmit(const char *s)
{
    if (!subscribed || !secured || mode != 1)
        return false;
    int mtu = ble_att_mtu(handle) - 3;
    if (mtu < 20)
        return false;
    for (size_t n = strlen(s); n;) {
        size_t part = n > (size_t)mtu ? (size_t)mtu : n;
        if (!notify(tx, s, part))
            return false;
        s += part;
        n -= part;
    }
    return true;
}
void ble_media(int key)
{
    if (mode != 2 || !secured)
        return;
    uint16_t n = key;
    notify(media, &n, 2);
    n = 0;
    notify(media, &n, 2);
}
void pointer(int x, int y, int wheel, int press)
{
    if (mode != 2 || !secured)
        return;
    int8_t data[] = {press, x, y, wheel};
    notify(mouse, data, 4);
}
void slide(bool next)
{
    if (mode != 2 || !secured)
        return;
    uint8_t key = next ? 0x4e : 0x4b;
    notify(keys, &key, 1);
    key = 0;
    notify(keys, &key, 1);
}
void reset_links(void)
{

    if (synced) {
        if (handle != BLE_HS_CONN_HANDLE_NONE)
            ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM);
        ble_store_clear();
        fast_end = now_ms() + 20000;
    }
}
static int tz(void)
{
    return app.zone;
}
static void sync_bt(void)
{
    synced = ble_hs_id_infer_auto(0, &address) == 0;
}
static void host(void *arg)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}
static bool started;
static void init_radio(void)
{
    if (started)
        return;
    started = true;
    incoming = xQueueCreateWithCaps(28, sizeof(packet_t), MALLOC_CAP_SPIRAM);
    if (!incoming || nimble_port_init() != ESP_OK)
        return;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_hs_cfg.sync_cb = sync_bt;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = ble_hs_cfg.sm_our_key_dist;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_store_config_init();
    if (ble_gatts_count_cfg(services) || ble_gatts_add_svcs(services))
        return;
    nimble_port_freertos_init(host);
}
void ble_start(void)
{
    gb_host_t h = {.send = transmit, .set_time = sync_clock, .tz_min = tz};
    gb_start(&h);
}
void ble_tick(void)
{
    static bool idle;
    static uint32_t step_at, update;
    static int steps;
    static unsigned interval;
    int want = app.charge_rest ? 0 : app.prefs.radio;
    if (want && !started)
        init_radio();
    if (!synced)
        return;
    uint32_t now = now_ms();
    if (mode != want) {
        if (ble_gap_adv_active())
            ble_gap_adv_stop();
        if (handle != BLE_HS_CONN_HANDLE_NONE)
            ble_gap_terminate(handle, BLE_ERR_REM_USER_CONN_TERM);
        mode = want;
        fast_end = now + 20000;
    }
    if (!mode || handle == BLE_HS_CONN_HANDLE_NONE) {
        if (app.connected) {
            fast_end = now + 12000;
            app.connected = false;
            update = now;
        }
        if (gb_on()) {
            gb_link(false);
            step_at = 0;
            interval = 0;
        }
        if (mode) {
            bool quick = !due(now, fast_end) && !app.dark;
            if (ble_gap_adv_active() && fast != quick)
                ble_gap_adv_stop();
            if (!ble_gap_adv_active())
                advertise(quick);
        }
        if (uxQueueMessagesWaiting(incoming))
            xQueueReset(incoming);
        return;
    }
    app.connected = secured;
    bool slow = app.dark || (mode == 1 && now - app.last_input > 12000);
    if (secured && (idle != slow || !update || due(now, update))) {
        struct ble_gap_upd_params p = {.itvl_min = slow ? 96 : 12,
                                       .itvl_max = slow ? 120 : 24,
                                       .latency = slow ? 3 : 0,
                                       .supervision_timeout = 500};
        ble_gap_update_params(handle, &p);
        idle = slow;
        update = now + 3600000;
    }
    if (gb_on() && (mode != 1 || !secured))
        gb_link(false);
    if (mode == 1 && secured) {
        if (gb_on() != subscribed) {
            gb_link(subscribed);
            step_at = now;
        }
        packet_t packet;
        // Hold writes during discovery until the encrypted UART subscription is ready.
        if (gb_on())
            for (int i = 0; i < 16 && xQueueReceive(incoming, &packet, 0) == pdTRUE; i++)
                gb_feed(packet.data, packet.size);
        if (interval != gb_activity_seconds()) {
            interval = gb_activity_seconds();
            step_at = now;
        }
        if (gb_on() && due(now, step_at)) {
            if (steps > app.pet.steps)
                steps = 0;
            gb_steps(app.pet.steps - steps);
            steps = app.pet.steps;
            step_at = now + interval * 1000;
        }
    }
}
