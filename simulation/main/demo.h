#ifndef FX580_DEMO_H
#define FX580_DEMO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    bool (*key_read)(uint8_t reg, uint8_t *value);
    bool (*key_write)(uint8_t reg, uint8_t value);
    bool (*panel_tx)(bool data, const uint8_t *bytes, size_t size);
    void (*panel_reset)(void);
    bool (*panel_wait)(void);
    void (*log)(const char *event, const char *label, unsigned code);
} demo_io_t;

typedef struct {
    const demo_io_t *io;
    bool panel_initialized;
} demo_t;

bool demo_init_keypad(demo_t *demo);
bool demo_show(demo_t *demo, const char *label);
bool demo_read_keys(demo_t *demo);

#endif
