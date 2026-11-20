// Touch panel as the PC-98 mouse, on the JC3248W535 (the AXS15231B's touch side, I2C at 0x3B).
//
// It behaves as on the Tab5 (touch_mouse.cpp there): the PC-98 mouse is relative and the panel absolute, so this is
// a trackpad. Dragging one finger moves the cursor by the distance the finger travelled, measured in PC-98 pixels
// through the same placement the picture is drawn with (lcd_panel_to_pc98 in lcd_spi.cpp). A quick tap is a left
// click; a quick tap with two fingers, where the controller reports two, is a right click.
// Software that uses the DOS mouse driver gets the cursor where the finger is instead (host_mouse_abs, mouse.c).
//
// The controller is read by a command: B5h ABh A5h 5Ah, 00h 00h, the length to return (16 bit), 00h 00h 00h. The
// answer is a gesture byte, the number of points, and six bytes per point with 12-bit X and Y in the panel's native
// portrait coordinates.
//
// On the DevKit there is no touch panel: s3_stubs.cpp answers touch_mouse_init() with false.

#include "board_pins.h"

#if BRD_TOUCH

#include <stdlib.h>
#include <string.h>

#ifndef TOUCH_DEBUG
#define TOUCH_DEBUG 0   // 1: print each new raw report on the console
#endif

#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "hid_input.h"
#include "touch_axs.h"

extern "C" {
#include <compiler.h>
#include <host.h>
}

extern "C" int ets_printf(const char *fmt, ...);

// Absolute pointing (mouse.c): while software keeps reading the DOS mouse driver's position, the finger's position is
// handed over to be set there instead of moving the cursor by motion. ABS_IDLE_MS after the last read, the panel is a
// trackpad again (software that reads the bus mouse itself).
#define ABS_IDLE_MS 1000
static volatile int16_t  s_abs_x, s_abs_y;
static volatile bool     s_abs_new;
static volatile uint32_t s_abs_read_ms;    // when software last read the position; 0 = never

static uint32_t now_ms(void) { return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS); }

static bool abs_active(void) {
    const uint32_t t = s_abs_read_ms;
    return t && now_ms() - t < ABS_IDLE_MS;
}

extern "C" int host_mouse_abs_fitted(void) { return 1; }

extern "C" int host_mouse_abs(SINT16 *x, SINT16 *y) {
    s_abs_read_ms = now_ms() | 1;
    if (!s_abs_new) return 0;
    *x = s_abs_x;
    *y = s_abs_y;
    s_abs_new = false;
    return 1;
}

static volatile int s_offset;   // touch_offset()

extern "C" int touch_offset(void) { return s_offset; }

extern "C" void touch_set_offset(int px) {
    if (px < 0) px = 0;
    if (px > TOUCH_OFFSET_MAX) px = TOUCH_OFFSET_MAX;
    s_offset = px - px % TOUCH_OFFSET_STEP;
}

static void abs_place(int x, int y) {
    x -= s_offset;
    y -= s_offset;
    s_abs_x = (int16_t)(x < 0 ? 0 : x);
    s_abs_y = (int16_t)(y < 0 ? 0 : y);
    s_abs_new = true;
}
extern "C" bool lcd_panel_to_pc98(int panel_x, int panel_y, int *out_x, int *out_y);

#define TP_POINTS 2
#define TP_LEN    (2 + 6 * TP_POINTS)

static i2c_master_dev_handle_t s_dev = nullptr;

// The points now on the panel, in native portrait coordinates. Returns how many (0 when nothing touches it), or -1
// when the read failed: that says nothing about the finger, and taken as a lift it would end a drag in a click.
static int tp_read(uint16_t *x, uint16_t *y) {
    static const uint8_t cmd[11] = { 0xb5, 0xab, 0xa5, 0x5a, 0x00, 0x00, TP_LEN >> 8, TP_LEN & 0xff, 0x00, 0x00, 0x00 };
    uint8_t d[TP_LEN];
    if (i2c_master_transmit_receive(s_dev, cmd, sizeof(cmd), d, sizeof(d), 50) != ESP_OK) return -1;
#if TOUCH_DEBUG
    static uint8_t last[8];
    if (memcmp(last, d, 8)) {
        memcpy(last, d, 8);
        ets_printf("tp %lu: %02x %02x | %02x %02x %02x %02x %02x %02x\n", (unsigned long)xTaskGetTickCount(),
                   d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
    }
#endif
    // Seen on the panel: once the finger is lifted, every read answers 02h in all bytes until the next touch, and
    // that pattern also turns up now and then during a touch. Its first byte is never 0 in a real report.
    if (d[0] != 0) return 0;
    const int n = d[1];
    if (n < 1 || n > TP_POINTS) return 0;
    int got = 0;
    for (int i = 0; i < n; i++) {
        const uint8_t *p = d + 2 + 6 * i;
        if ((p[0] & 0xc0) == 0x40) continue;   // the top two bits: 00h landed, 80h held, 40h lifted
        x[got] = (uint16_t)(((p[0] & 0x0f) << 8) | p[1]);
        y[got] = (uint16_t)(((p[2] & 0x0f) << 8) | p[3]);
        got++;
    }
    return got;
}

// A finger moves the cursor 1.5 PC-98 pixels per PC-98 pixel of travel (the Tab5's default); the fraction left over
// is carried, so a slow drag still moves the cursor.
#define GAIN4 6
static int s_rem_x, s_rem_y;

static int scaled(int d, int *rem) {
    const int v = d * GAIN4 + *rem;
    const int out = v / 4;           // toward zero; the remainder keeps the sign
    *rem = v - out * 4;
    return out;
}

// A tap is a contact that ends quickly without going anywhere.
#define TAP_MAX_MS    250
#define TAP_MAX_MOVE  12   // PC-98 pixels
#define CLICK_HOLD_MS 40
#define POLL_MS       15   // ~66Hz; the emulated mouse is polled far slower

static void click(uint8_t mask) {
    hid_mouse_delta(0, 0, mask);
    vTaskDelay(pdMS_TO_TICKS(CLICK_HOLD_MS));
    hid_mouse_delta(0, 0, 0);
}

// The first reports of a contact are not trusted for motion: the position they give can still be settling, and a
// move taken from them throws the cursor away from where the user was about to tap.
#define SETTLE_SAMPLES 2
// Until the finger has moved this far from where it landed, nothing moves: the wobble of a tapping finger would
// otherwise carry the cursor off the target before the click.
#define DEADZONE      6    // PC-98 pixels
// A step this large between two polls (15 ms apart) is not a finger moving; the contact is re-anchored there instead.
#define JUMP_MAX      48   // PC-98 pixels
// Reports of no contact needed in a row before the finger counts as lifted, so one dropped report mid-drag does not
// end it.
#define LIFT_SAMPLES  2

static void touch_task(void *arg) {
    (void)arg;
    bool down = false;          // a contact is in progress
    bool moving = false;        // the finger has left the dead zone
    bool placed = false;        // this contact has put the cursor somewhere (absolute pointing)
    int  prev_x = 0, prev_y = 0;
    int  start_x = 0, start_y = 0;
    int  samples = 0;           // reports seen in this contact
    int  empty = 0;             // consecutive reports of no contact
    int  reach = 0;             // furthest distance from the landing point, PC-98 pixels
    int  fingers_max = 0;       // most fingers seen during this contact
    TickType_t t_down = 0;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        uint16_t tx[TP_POINTS], ty[TP_POINTS];
        const int cnt = tp_read(tx, ty);
        if (cnt < 0) continue;
        if (cnt > 0) {
            empty = 0;
            int px = 0, py = 0;
            if (!lcd_panel_to_pc98(tx[0], ty[0], &px, &py)) continue;   // in the margin; ignore rather than jump
            if (!down) {
                down = true;
                moving = false;
                samples = 0;
                reach = 0;
                s_rem_x = s_rem_y = 0;
                fingers_max = cnt;
                placed = false;
                t_down = xTaskGetTickCount();
            }
            if (cnt > fingers_max) fingers_max = cnt;
            samples++;
            if (samples <= SETTLE_SAMPLES) {
                start_x = px;
                start_y = py;
                if (samples == SETTLE_SAMPLES && cnt == 1 && abs_active() && !s_offset) abs_place(px, py);
            } else if (cnt == 1 && abs_active()) {   // the cursor goes where the finger is
                const int r = abs(px - start_x) + abs(py - start_y);
                if (r > reach) reach = r;
                // With an offset the cursor is aimed by dragging and a tap clicks it where it is: the contact moves
                // it only once it is no tap (moved away, or held).
                const bool tap = reach <= TAP_MAX_MOVE &&
                                 (xTaskGetTickCount() - t_down) * portTICK_PERIOD_MS <= TAP_MAX_MS;
                if (!s_offset || !tap) {
                    if (px != prev_x || py != prev_y || !placed) abs_place(px, py);
                    placed = true;
                }
            } else if (cnt == 1) {   // a second finger moves the reported first contact around; only one steers
                const int dx = px - prev_x, dy = py - prev_y;
                if (abs(dx) + abs(dy) > JUMP_MAX) {
                    start_x = px;
                    start_y = py;
                } else {
                    const int r = abs(px - start_x) + abs(py - start_y);
                    if (r > reach) reach = r;
                    if (!moving && r > DEADZONE) moving = true;
                    if (moving && (dx || dy)) {
                        const int mx = scaled(dx, &s_rem_x), my = scaled(dy, &s_rem_y);
                        if (mx || my) hid_mouse_delta(mx, my, 0);
                    }
                }
            }
            prev_x = px;
            prev_y = py;
        } else if (down && ++empty >= LIFT_SAMPLES) {
            down = false;
            const uint32_t held = (xTaskGetTickCount() - t_down) * portTICK_PERIOD_MS;
            if (held <= TAP_MAX_MS && reach <= TAP_MAX_MOVE) click(fingers_max >= 2 ? 0x02 : 0x01);
        }
    }
}

extern "C" bool touch_mouse_init(void) {
    i2c_master_bus_config_t bc = {};
    bc.i2c_port = I2C_NUM_0;
    bc.sda_io_num = (gpio_num_t)BRD_TP_SDA;
    bc.scl_io_num = (gpio_num_t)BRD_TP_SCL;
    bc.clk_source = I2C_CLK_SRC_DEFAULT;
    bc.glitch_ignore_cnt = 7;
    bc.flags.enable_internal_pullup = 1;
    i2c_master_bus_handle_t bus;
    if (i2c_new_master_bus(&bc, &bus) != ESP_OK) {
        ets_printf("touch: i2c bus FAIL\n");
        return false;
    }
    i2c_device_config_t dc = {};
    dc.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dc.device_address = BRD_TP_ADDR;
    dc.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus, &dc, &s_dev) != ESP_OK) {
        ets_printf("touch: i2c device FAIL\n");
        return false;
    }
    hid_map_init();
    hid_mouse_attach();
    xTaskCreatePinnedToCore(touch_task, "touch", 3072, nullptr, 4, nullptr, 0);
    ets_printf("touch: panel mouse ready (tap=left, 2-finger tap=right)\n");
    return true;
}

#endif
