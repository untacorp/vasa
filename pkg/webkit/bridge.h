#ifndef VASA_BRIDGE_H
#define VASA_BRIDGE_H

#include <stdint.h>

typedef void (*vasa_gcallback_fn)(void);
typedef void (*vasa_uri_scheme_fn)(void *request, void *user_data);
typedef void (*vasa_destroy_fn)(void *data);
typedef void (*vasa_closure_notify_fn)(void *data, void *closure);

void *vasa_mbox_new(void *window, void *vbox, void *webview, void *web_context, void *ucm);
void vasa_mbox_retain(void *mbox);
void vasa_mbox_release_ref(void *mbox);
void vasa_mbox_set_signals(
    void *mbox,
    unsigned long destroy_id,
    unsigned long load_id,
    unsigned long fail_id,
    unsigned long msg_id,
    unsigned long policy_id
);
int32_t vasa_mbox_set_init_script(
    void *mbox,
    const char *script,
    const char *allow_patterns_nl
);
void vasa_mbox_free(void *mbox);

void vasa_mbox_set_nav_intercept(void *mbox, int32_t enabled);
int32_t vasa_mbox_peek_nav_len(const void *mbox);
int32_t vasa_mbox_peek_nav_kind(const void *mbox);
int32_t vasa_mbox_peek_nav_into(const void *mbox, uint8_t *out, uint64_t cap);
void vasa_mbox_resolve_nav(void *mbox, int32_t decision_code);

int32_t vasa_mbox_copy_token(const void *mbox, uint8_t *out, uint64_t cap);
void *vasa_mbox_webview(void *mbox);
int32_t vasa_mbox_closed(const void *mbox);
int32_t vasa_mbox_current_uri_len(const void *mbox);
int32_t vasa_mbox_copy_current_uri(const void *mbox, uint8_t *out, uint64_t cap);

int32_t vasa_mbox_peek_len(const void *mbox);
uint64_t vasa_mbox_peek_nav_id(const void *mbox);
int32_t vasa_mbox_peek_origin_len(const void *mbox);
int32_t vasa_mbox_copy_origin(const void *mbox, uint8_t *out, uint64_t cap);
int32_t vasa_mbox_pop_into(void *mbox, uint8_t *out, uint64_t cap);

int32_t vasa_mbox_peek_uri_len(const void *mbox);
int32_t vasa_mbox_peek_uri_into(const void *mbox, uint8_t *out, uint64_t cap);
void vasa_mbox_reply_uri(
    void *mbox,
    uint16_t status,
    const char *mime,
    const uint8_t *body,
    uint64_t len
);
void vasa_mbox_reject_uri(void *mbox, const char *message);

void vasa_mbox_eval_js(void *mbox, const char *script, uint64_t len);
void vasa_mbox_eval_js_for_nav(
    void *mbox,
    uint64_t expected_nav_id,
    const char *script,
    uint64_t len
);
int32_t vasa_mbox_emit_js_async(void *mbox, const char *script, uint64_t len);
void vasa_mbox_request_close_async(void *mbox);
int32_t vasa_mbox_pump_async(void *mbox);

vasa_gcallback_fn vasa_window_destroy_cb(void);
vasa_gcallback_fn vasa_script_message_cb(void);
vasa_uri_scheme_fn vasa_uri_scheme_cb(void);
vasa_gcallback_fn vasa_load_changed_cb(void);
vasa_gcallback_fn vasa_load_failed_cb(void);
vasa_gcallback_fn vasa_decide_policy_cb(void);
vasa_destroy_fn vasa_mbox_destroy_cb(void);
vasa_closure_notify_fn vasa_mbox_closure_cb(void);

#endif
