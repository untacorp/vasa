#ifndef VASA_BRIDGE_H
#define VASA_BRIDGE_H

#include <stdint.h>

typedef void (*vasa_gcallback_fn)(void);

void *vasa_mbox_new(void *window, void *webview);
void vasa_mbox_free(void *mbox);
void *vasa_mbox_window(void *mbox);
void *vasa_mbox_webview(void *mbox);
int32_t vasa_mbox_closed(const void *mbox);
int32_t vasa_mbox_peek_len(const void *mbox);
int32_t vasa_mbox_pop_into(void *mbox, uint8_t *out, uint64_t cap);

vasa_gcallback_fn vasa_window_destroy_cb(void);
vasa_gcallback_fn vasa_script_message_cb(void);

#endif
