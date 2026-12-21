#include "wokwi-api.h"
#include "protocol.h"

#include <string.h>

typedef struct {
    pin_t rows[KEYPAD_ROWS], cols[KEYPAD_COLS], irq, reset;
    uint8_t registers[0x33];
    uint8_t address;
    bool address_pending;
    uint8_t fifo[TCA_FIFO_SIZE];
    uint8_t head, count, active_row;
    bool down[KEYPAD_ROWS][KEYPAD_COLS];
    uint8_t debounce[KEYPAD_ROWS][KEYPAD_COLS];
} keypad_t;

static keypad_t keypad;

static void update_irq(keypad_t *k)
{
    bool asserted = k->registers[TCA_CFG] & k->registers[TCA_INT_STAT] &
                    (TCA_KEY_INT | TCA_OVERFLOW_INT);
    pin_mode(k->irq, asserted ? OUTPUT_LOW : INPUT);
}

static void enqueue(keypad_t *k, uint8_t event)
{
    if (k->count == TCA_FIFO_SIZE) {
        k->registers[TCA_INT_STAT] |= TCA_OVERFLOW_INT;
        if (!(k->registers[TCA_CFG] & 0x20)) {
            update_irq(k);
            return;
        }
        k->head = (k->head + 1) % TCA_FIFO_SIZE;
        --k->count;
    }
    k->fifo[(k->head + k->count) % TCA_FIFO_SIZE] = event;
    ++k->count;
    k->registers[TCA_INT_STAT] |= TCA_KEY_INT;
    update_irq(k);
}

static bool row_enabled(const keypad_t *k, unsigned row)
{
    return (k->registers[TCA_KP_GPIO1] >> row) & 1;
}

static bool col_enabled(const keypad_t *k, unsigned col)
{
    return (k->registers[TCA_KP_GPIO2 + col / 8] >> (col % 8)) & 1;
}

static void scan_row(void *user_data)
{
    keypad_t *k = user_data;
    if (pin_read(k->reset) == LOW) {
        return;
    }
    unsigned row = k->active_row;
    if (row_enabled(k, row)) {
        for (unsigned col = 0; col < KEYPAD_COLS; ++col) {
            if (!col_enabled(k, col)) {
                continue;
            }
            bool pressed = pin_read(k->cols[col]) == LOW;
            if (pressed == k->down[row][col]) {
                k->debounce[row][col] = 0;
            } else if (++k->debounce[row][col] >= 8) {
                k->down[row][col] = pressed;
                k->debounce[row][col] = 0;
                uint8_t code = 1 + 10 * row + col;
                enqueue(k, pressed ? code | TCA_PRESS : code);
            }
        }
    }
    pin_mode(k->rows[row], INPUT);
    k->active_row = (row + 1) % KEYPAD_ROWS;
    if (row_enabled(k, k->active_row)) {
        pin_mode(k->rows[k->active_row], OUTPUT_LOW);
    }
}

static void reset_changed(void *user_data, pin_t pin, uint32_t level)
{
    (void)pin;
    keypad_t *k = user_data;
    if (level == HIGH) {
        return;
    }
    pin_mode(k->rows[k->active_row], INPUT);
    memset(k->registers, 0, sizeof(k->registers));
    memset(k->debounce, 0, sizeof(k->debounce));
    memset(k->down, 0, sizeof(k->down));
    k->head = k->count = k->address = k->active_row = 0;
    k->address_pending = false;
    update_irq(k);
}

static bool connected(void *user_data, uint32_t address, bool read)
{
    (void)address;
    keypad_t *k = user_data;
    if (pin_read(k->reset) == LOW) {
        return false;
    }
    if (!read) {
        k->address_pending = true;
    }
    return true;
}

static uint8_t read_byte(void *user_data)
{
    keypad_t *k = user_data;
    uint8_t reg = k->address++;
    if (reg == TCA_EVENT_COUNT) {
        return k->count;
    }
    if (reg >= TCA_EVENT_A && reg < TCA_EVENT_A + TCA_FIFO_SIZE) {
        if (!k->count) {
            return 0;
        }
        uint8_t event = k->fifo[k->head];
        k->head = (k->head + 1) % TCA_FIFO_SIZE;
        --k->count;
        return event;
    }
    return reg < sizeof(k->registers) ? k->registers[reg] : 0;
}

static bool write_byte(void *user_data, uint8_t value)
{
    keypad_t *k = user_data;
    if (k->address_pending) {
        k->address = value;
        k->address_pending = false;
        return true;
    }
    uint8_t reg = k->address++;
    switch (reg) {
    case TCA_INT_STAT:
        k->registers[reg] &= ~value;
        if (k->count && !(k->registers[TCA_CFG] & 0x10)) {
            k->registers[reg] |= TCA_KEY_INT;
        }
        update_irq(k);
        break;
    case TCA_CFG:
        k->registers[reg] = value;
        update_irq(k);
        break;
    case TCA_KP_GPIO1:
    case TCA_KP_GPIO2:
    case TCA_KP_GPIO3:
        k->registers[reg] = value;
        break;
    }
    return true;
}

void chip_init(void)
{
    keypad_t *k = &keypad;
    k->irq = pin_init("INT", INPUT);
    k->reset = pin_init("RST", INPUT_PULLUP);
    for (unsigned row = 0; row < KEYPAD_ROWS; ++row) {
        char name[] = {'R', '0' + row, 0};
        k->rows[row] = pin_init(name, INPUT);
    }
    for (unsigned col = 0; col < KEYPAD_COLS; ++col) {
        char name[] = {'C', '0' + col, 0};
        k->cols[col] = pin_init(name, INPUT_PULLUP);
    }
    i2c_init(&(i2c_config_t){
        .user_data = k, .address = TCA_ADDRESS,
        .scl = pin_init("SCL", INPUT_PULLUP), .sda = pin_init("SDA", INPUT_PULLUP),
        .connect = connected, .read = read_byte, .write = write_byte,
    });
    pin_watch(k->reset, &(pin_watch_config_t){
        .user_data = k, .edge = FALLING, .pin_change = reset_changed,
    });
    timer_t scanner = timer_init(&(timer_config_t){.user_data = k, .callback = scan_row});
    timer_start(scanner, 100, true);
}
