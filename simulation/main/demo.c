#include "demo.h"
#include "protocol.h"

#include <string.h>

static const char *const labels[KEYPAD_ROWS * 10] = {
#include "keymap.inc"
};

/* Five columns per 5x7 glyph, least significant bit at the top. */
static const uint8_t glyphs[][5] = {
    ['A' - ' '] = {0x7e, 0x11, 0x11, 0x11, 0x7e},
    ['C' - ' '] = {0x3e, 0x41, 0x41, 0x41, 0x22},
    ['D' - ' '] = {0x7f, 0x41, 0x41, 0x22, 0x1c},
    ['E' - ' '] = {0x7f, 0x49, 0x49, 0x49, 0x41},
    ['F' - ' '] = {0x7f, 0x09, 0x09, 0x09, 0x01},
    ['G' - ' '] = {0x3e, 0x41, 0x49, 0x49, 0x7a},
    ['H' - ' '] = {0x7f, 0x08, 0x08, 0x08, 0x7f},
    ['I' - ' '] = {0x00, 0x41, 0x7f, 0x41, 0x00},
    ['K' - ' '] = {0x7f, 0x08, 0x14, 0x22, 0x41},
    ['L' - ' '] = {0x7f, 0x40, 0x40, 0x40, 0x40},
    ['M' - ' '] = {0x7f, 0x02, 0x0c, 0x02, 0x7f},
    ['N' - ' '] = {0x7f, 0x04, 0x08, 0x10, 0x7f},
    ['O' - ' '] = {0x3e, 0x41, 0x41, 0x41, 0x3e},
    ['P' - ' '] = {0x7f, 0x09, 0x09, 0x09, 0x06},
    ['Q' - ' '] = {0x3e, 0x41, 0x51, 0x21, 0x5e},
    ['R' - ' '] = {0x7f, 0x09, 0x19, 0x29, 0x46},
    ['S' - ' '] = {0x46, 0x49, 0x49, 0x49, 0x31},
    ['T' - ' '] = {0x01, 0x01, 0x7f, 0x01, 0x01},
    ['U' - ' '] = {0x3f, 0x40, 0x40, 0x40, 0x3f},
    ['W' - ' '] = {0x3f, 0x40, 0x38, 0x40, 0x3f},
    ['X' - ' '] = {0x63, 0x14, 0x08, 0x14, 0x63},
    ['Y' - ' '] = {0x07, 0x08, 0x70, 0x08, 0x07},
    ['0' - ' '] = {0x3e, 0x51, 0x49, 0x45, 0x3e},
    ['1' - ' '] = {0x00, 0x42, 0x7f, 0x40, 0x00},
    ['2' - ' '] = {0x62, 0x51, 0x49, 0x49, 0x46},
    ['3' - ' '] = {0x22, 0x41, 0x49, 0x49, 0x36},
    ['4' - ' '] = {0x18, 0x14, 0x12, 0x7f, 0x10},
    ['5' - ' '] = {0x27, 0x45, 0x45, 0x45, 0x39},
    ['6' - ' '] = {0x3c, 0x4a, 0x49, 0x49, 0x30},
    ['7' - ' '] = {0x01, 0x71, 0x09, 0x05, 0x03},
    ['8' - ' '] = {0x36, 0x49, 0x49, 0x49, 0x36},
    ['9' - ' '] = {0x06, 0x49, 0x49, 0x29, 0x1e},
    ['(' - ' '] = {0x00, 0x1c, 0x22, 0x41, 0x00},
    [')' - ' '] = {0x00, 0x41, 0x22, 0x1c, 0x00},
    ['+' - ' '] = {0x08, 0x08, 0x3e, 0x08, 0x08},
    ['-' - ' '] = {0x08, 0x08, 0x08, 0x08, 0x08},
    ['*' - ' '] = {0x14, 0x08, 0x3e, 0x08, 0x14},
    ['/' - ' '] = {0x20, 0x10, 0x08, 0x04, 0x02},
    ['.' - ' '] = {0x00, 0x60, 0x60, 0x00, 0x00},
    ['=' - ' '] = {0x14, 0x14, 0x14, 0x14, 0x14},
};

static _Alignas(4) uint8_t framebuffer[EPD_BYTES];

static void draw_label(const char *label)
{
    memset(framebuffer, 0xff, sizeof(framebuffer));
    size_t length = strlen(label);
    unsigned scale = length <= 2 ? 7 : 3;
    unsigned width = (6 * length - 1) * scale;
    if (!length || width > EPD_WIDTH) {
        return;
    }
    unsigned left = (EPD_WIDTH - width) / 2;
    unsigned top = (EPD_HEIGHT - 7 * scale) / 2;
    for (size_t i = 0; i < length; ++i) {
        char ch = label[i];
        if (ch >= 'a' && ch <= 'z') {
            ch -= 'a' - 'A';
        }
        if (ch < ' ' || (size_t)(ch - ' ') >= sizeof(glyphs) / sizeof(glyphs[0])) {
            continue;
        }
        const uint8_t *glyph = glyphs[ch - ' '];
        for (unsigned y = 0; y < 7 * scale; ++y) {
            for (unsigned x = 0; x < 5 * scale; ++x) {
                if (glyph[x / scale] & (1 << (y / scale))) {
                    unsigned px = left + i * 6 * scale + x;
                    framebuffer[(top + y) * EPD_STRIDE + px / 8] &= ~(0x80 >> (px % 8));
                }
            }
        }
    }
}

static bool command(const demo_io_t *io, uint8_t opcode, const uint8_t *data, size_t length)
{
    return io->panel_tx(false, &opcode, 1) && (!length || io->panel_tx(true, data, length));
}

static bool init_panel(const demo_io_t *io)
{
    io->panel_reset();
    return io->panel_wait() && command(io, 0x12, NULL, 0) && io->panel_wait() &&
           command(io, 0x01, (uint8_t[]){249, 0, 0}, 3) &&
           command(io, 0x11, (uint8_t[]){0x03}, 1) &&
           command(io, 0x44, (uint8_t[]){0, EPD_STRIDE - 1}, 2) &&
           command(io, 0x45, (uint8_t[]){0, 0, 249, 0}, 4) &&
           command(io, 0x3c, (uint8_t[]){0x05}, 1) &&
           command(io, 0x18, (uint8_t[]){0x80}, 1);
}

bool demo_init_keypad(demo_t *demo)
{
    const demo_io_t *io = demo->io;
    return io->key_write(TCA_KP_GPIO1, 0x3f) &&
           io->key_write(TCA_KP_GPIO2, 0xff) &&
           io->key_write(TCA_KP_GPIO3, 0x01) &&
           io->key_write(TCA_CFG, TCA_KEY_INT | TCA_OVERFLOW_INT);
}

bool demo_show(demo_t *demo, const char *label)
{
    const demo_io_t *io = demo->io;
    if (!demo->panel_initialized) {
        demo->panel_initialized = init_panel(io);
    }
    draw_label(label);
    if (!demo->panel_initialized || !io->panel_wait() ||
        !command(io, 0x4e, (uint8_t[]){0}, 1) ||
        !command(io, 0x4f, (uint8_t[]){0, 0}, 2) ||
        !command(io, 0x24, framebuffer, sizeof(framebuffer)) ||
        !command(io, 0x22, (uint8_t[]){0xf7}, 1) ||
        !command(io, 0x20, NULL, 0) || !io->panel_wait()) {
        demo->panel_initialized = false;
        io->log("DISPLAY ERROR", label, 0);
        return false;
    }
    io->log("DISPLAY", label, 0);
    return true;
}

bool demo_read_keys(demo_t *demo)
{
    const demo_io_t *io = demo->io;
    uint8_t status, count;
    if (!io->key_read(TCA_INT_STAT, &status) || !io->key_read(TCA_EVENT_COUNT, &count)) {
        return false;
    }
    if (status & TCA_OVERFLOW_INT) {
        io->log("KEYPAD OVERFLOW", NULL, 0);
    }
    for (uint8_t i = 0; i < (count & 0x0f) && i < TCA_FIFO_SIZE; ++i) {
        uint8_t event;
        if (!io->key_read(TCA_EVENT_A, &event)) {
            return false;
        }
        unsigned code = event & 0x7f;
        if ((event & TCA_PRESS) && code < sizeof(labels) / sizeof(labels[0]) && labels[code]) {
            io->log("KEY", labels[code], code);
            demo_show(demo, labels[code]);
        }
    }
    return io->key_write(TCA_INT_STAT, status);
}
