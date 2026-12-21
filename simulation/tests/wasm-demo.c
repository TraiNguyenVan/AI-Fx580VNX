#include "demo.h"

extern __attribute__((import_name("keyRead"))) int read_key(uint8_t reg);
extern __attribute__((import_name("keyWrite"))) bool write_key(uint8_t reg, uint8_t value);
extern __attribute__((import_name("panelTx"))) bool tx_panel(bool data, const uint8_t *bytes, size_t size);
extern __attribute__((import_name("panelReset"))) void reset_panel(void);
extern __attribute__((import_name("panelWait"))) bool wait_panel(void);
extern __attribute__((import_name("logEvent"))) void log_event(const char *event, const char *label, unsigned code);

static bool key_read(uint8_t reg, uint8_t *value)
{
    int result = read_key(reg);
    if (result < 0) {
        return false;
    }
    *value = result;
    return true;
}

static const demo_io_t io = {
    .key_read = key_read, .key_write = write_key, .panel_tx = tx_panel,
    .panel_reset = reset_panel, .panel_wait = wait_panel, .log = log_event,
};
static demo_t demo = {.io = &io};

__attribute__((export_name("boot"))) bool boot(void)
{
    demo = (demo_t){.io = &io};
    return demo_init_keypad(&demo) && demo_show(&demo, "Ready");
}

__attribute__((export_name("service"))) bool service(void)
{
    return demo_read_keys(&demo);
}
