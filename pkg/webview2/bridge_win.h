#ifndef VASA_WEBVIEW2_BRIDGE_H
#define VASA_WEBVIEW2_BRIDGE_H

#include <stdint.h>

void *vasa_wv2_window_open(
    const char *title,
    int32_t width,
    int32_t height,
    int32_t min_width,
    int32_t min_height,
    int32_t resizable,
    int32_t decorations,
    int32_t fullscreen,
    int32_t devtools,
    int32_t visible,
    const char *user_agent
);

void vasa_wv2_mbox_retain(void *mbox);
void vasa_wv2_mbox_release_ref(void *mbox);
void vasa_wv2_mbox_free(void *mbox);

uint64_t vasa_wv2_handle_register(void *mbox);
void *vasa_wv2_handle_mbox(uint64_t handle_id);
int32_t vasa_wv2_handle_closed(uint64_t handle_id);
void vasa_wv2_handle_close(uint64_t handle_id);

void vasa_wv2_mbox_load_html(void *mbox, const char *html);
void vasa_wv2_mbox_load_uri(void *mbox, const char *uri);

void vasa_wv2_mbox_set_intercept_close(void *mbox, int32_t enabled);
void vasa_wv2_mbox_set_title(void *mbox, const char *title);
void vasa_wv2_mbox_set_size(void *mbox, int32_t width, int32_t height);
void vasa_wv2_mbox_set_min_size(void *mbox, int32_t min_width, int32_t min_height);
void vasa_wv2_mbox_set_resizable(void *mbox, int32_t resizable);
void vasa_wv2_mbox_set_decorations(void *mbox, int32_t decorations);
void vasa_wv2_mbox_set_fullscreen(void *mbox, int32_t fullscreen);
void vasa_wv2_mbox_set_visible(void *mbox, int32_t visible);
void vasa_wv2_mbox_set_position(void *mbox, int32_t x, int32_t y);
void vasa_wv2_mbox_center(void *mbox);
void vasa_wv2_mbox_minimize(void *mbox);
void vasa_wv2_mbox_maximize(void *mbox);
void vasa_wv2_mbox_unmaximize(void *mbox);
void vasa_wv2_mbox_set_always_on_top(void *mbox, int32_t always_on_top);
void vasa_wv2_mbox_focus(void *mbox);
int32_t vasa_wv2_mbox_get_size(const void *mbox, int32_t *out_w, int32_t *out_h);
void *vasa_wv2_mbox_run_file_dialog(
    void *mbox,
    int32_t action,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filters_spec
);
void *vasa_wv2_clipboard_read(void);
int32_t vasa_wv2_clipboard_write(const char *text);
int32_t vasa_wv2_owned_str_len(const void *ptr);
int32_t vasa_wv2_owned_str_copy(const void *ptr, uint8_t *out, uint64_t cap);
void vasa_wv2_owned_str_free(void *ptr);
int32_t vasa_wv2_mbox_set_init_script(
    void *mbox,
    const char *script,
    const char *allow_patterns_nl
);

void vasa_wv2_mbox_set_nav_intercept(void *mbox, int32_t enabled);
int32_t vasa_wv2_mbox_peek_nav_len(const void *mbox);
int32_t vasa_wv2_mbox_peek_nav_kind(const void *mbox);
int32_t vasa_wv2_mbox_peek_nav_into(const void *mbox, uint8_t *out, uint64_t cap);
void vasa_wv2_mbox_resolve_nav(void *mbox, int32_t decision_code);

int32_t vasa_wv2_mbox_copy_token(const void *mbox, uint8_t *out, uint64_t cap);
int32_t vasa_wv2_mbox_closed(const void *mbox);
int32_t vasa_wv2_mbox_live(const void *mbox);
int32_t vasa_wv2_mbox_current_uri_len(const void *mbox);
int32_t vasa_wv2_mbox_copy_current_uri(const void *mbox, uint8_t *out, uint64_t cap);

int32_t vasa_wv2_mbox_peek_len(const void *mbox);
uint64_t vasa_wv2_mbox_peek_nav_id(const void *mbox);
int32_t vasa_wv2_mbox_peek_origin_len(const void *mbox);
int32_t vasa_wv2_mbox_copy_origin(const void *mbox, uint8_t *out, uint64_t cap);
int32_t vasa_wv2_mbox_pop_into(void *mbox, uint8_t *out, uint64_t cap);

int32_t vasa_wv2_mbox_peek_uri_len(const void *mbox);
int32_t vasa_wv2_mbox_peek_uri_into(const void *mbox, uint8_t *out, uint64_t cap);
void vasa_wv2_mbox_reply_uri(
    void *mbox,
    uint16_t status,
    const char *mime,
    const uint8_t *body,
    uint64_t len
);
void vasa_wv2_mbox_reject_uri(void *mbox, const char *message);

void vasa_wv2_mbox_eval_js(void *mbox, const char *script, uint64_t len);
void vasa_wv2_mbox_eval_js_for_nav(
    void *mbox,
    uint64_t expected_nav_id,
    const char *script,
    uint64_t len
);
int32_t vasa_wv2_mbox_pump_async(void *mbox);
void vasa_wv2_pump_events(int32_t blocking);

void *vasa_wv2_loop_new(void);
void vasa_wv2_loop_free(void *loop);
uint64_t vasa_wv2_loop_attach(void *loop, void *mbox);
void *vasa_wv2_loop_window_mbox(void *loop, uint64_t window_id);
int32_t vasa_wv2_loop_close_window(void *loop, uint64_t window_id);
int32_t vasa_wv2_loop_discard_window(void *loop, uint64_t window_id);
uint64_t vasa_wv2_loop_window_count(const void *loop);
int32_t vasa_wv2_loop_pump_async(void *loop);
int32_t vasa_wv2_loop_poll_evt(
    void *loop,
    uint64_t *out_window_id,
    int32_t *out_kind,
    int32_t *out_arg0,
    int32_t *out_arg1
);

#endif
