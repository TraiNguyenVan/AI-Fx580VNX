#include "wokwi-api.h"
#include "protocol.h"

#include <string.h>

typedef struct {
    buffer_t display;
    spi_dev_t spi;
    timer_t refresh_timer;
    pin_t cs, dc, reset, busy, fault;
    uint8_t incoming[EPD_BYTES], ram[EPD_BYTES];
    uint8_t command, x;
    uint16_t y;
    bool selected, data, refreshing, pixels_pending;
} panel_t;

static panel_t panel;

static void paint(panel_t *p)
{
    uint8_t line[EPD_WIDTH * 4];
    memset(line, 255, sizeof(line));
    for (unsigned y = 0; y < EPD_HEIGHT; ++y) {
        for (unsigned x = 0; x < EPD_WIDTH; ++x) {
            bool white = p->ram[y * EPD_STRIDE + x / 8] & (0x80 >> (x % 8));
            uint8_t ink = white ? 255 : 0;
            line[x * 4] = line[x * 4 + 1] = line[x * 4 + 2] = ink;
        }
        buffer_write(p->display, y * sizeof(line), line, sizeof(line));
    }
}

static void update_busy(panel_t *p)
{
    pin_write(p->busy, p->refreshing || pin_read(p->fault) == LOW ? HIGH : LOW);
}

static void refresh_done(void *user_data)
{
    panel_t *p = user_data;
    if (p->pixels_pending) {
        paint(p);
        p->pixels_pending = false;
    }
    p->refreshing = false;
    update_busy(p);
}

static void signal_changed(void *user_data, pin_t pin, uint32_t level)
{
    panel_t *p = user_data;
    if (pin == p->reset && level == LOW) {
        timer_stop(p->refresh_timer);
        p->command = p->x = p->y = 0;
        p->pixels_pending = p->refreshing = false;
        memset(p->ram, 255, sizeof(p->ram));
    }
    update_busy(p);
}

static void receive_command(panel_t *p, uint8_t command)
{
    p->command = command;
    if (command == 0x12) {
        p->x = p->y = 0;
        p->pixels_pending = false;
    }
    if (command == 0x12 || command == 0x20) {
        p->refreshing = true;
        update_busy(p);
        timer_start(p->refresh_timer, command == 0x20 ? 80000 : 10000, false);
    }
}

/* The V4 demo uses full-width RAM writes, with X then Y incrementing. */
static void receive_data(panel_t *p, const uint8_t *bytes, uint32_t count)
{
    switch (p->command) {
    case 0x4e:
        p->x = bytes[0] % EPD_STRIDE;
        break;
    case 0x4f:
        if (count >= 2) {
            p->y = (bytes[0] | bytes[1] << 8) % EPD_HEIGHT;
        }
        break;
    case 0x24:
        for (uint32_t i = 0; i < count; ++i) {
            p->ram[p->y * EPD_STRIDE + p->x] = bytes[i];
            if (++p->x == EPD_STRIDE) {
                p->x = 0;
                p->y = (p->y + 1) % EPD_HEIGHT;
            }
        }
        p->pixels_pending = true;
        break;
    }
}

static void received(void *user_data, uint8_t *bytes, uint32_t count)
{
    panel_t *p = user_data;
    if (count && pin_read(p->reset) == HIGH) {
        if (p->data) {
            receive_data(p, bytes, count);
        } else {
            receive_command(p, bytes[0]);
        }
    }
    if (p->selected) {
        spi_start(p->spi, p->incoming, sizeof(p->incoming));
    }
}

static void select_changed(void *user_data, pin_t pin, uint32_t level)
{
    (void)pin;
    panel_t *p = user_data;
    p->selected = level == LOW;
    if (p->selected) {
        p->data = pin_read(p->dc) == HIGH;
        spi_start(p->spi, p->incoming, sizeof(p->incoming));
    } else {
        spi_stop(p->spi);
    }
}

void chip_init(void)
{
    panel_t *p = &panel;
    p->cs = pin_init("CS", INPUT_PULLUP);
    p->dc = pin_init("DC", INPUT);
    p->reset = pin_init("RST", INPUT_PULLUP);
    p->busy = pin_init("BUSY", OUTPUT_LOW);
    p->fault = pin_init("FAULT", INPUT_PULLUP);
    p->spi = spi_init(&(spi_config_t){
        .user_data = p, .sck = pin_init("CLK", INPUT), .mosi = pin_init("DIN", INPUT),
        .miso = NO_PIN, .mode = 0, .done = received,
    });
    p->refresh_timer = timer_init(&(timer_config_t){.user_data = p, .callback = refresh_done});
    pin_watch(p->cs, &(pin_watch_config_t){
        .user_data = p, .edge = BOTH, .pin_change = select_changed,
    });
    const pin_watch_config_t control = {.user_data = p, .edge = BOTH, .pin_change = signal_changed};
    pin_watch(p->reset, &control);
    pin_watch(p->fault, &control);
    uint32_t width, height;
    p->display = framebuffer_init(&width, &height);
    memset(p->ram, 255, sizeof(p->ram));
    if (width == EPD_WIDTH && height == EPD_HEIGHT) {
        paint(p);
    }
}
