#include "bridge.h"

#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void *webkit_javascript_result_get_js_value(void *js_result);
extern int32_t jsc_value_is_string(void *value);
extern char *jsc_value_to_string(void *value);
extern const char *webkit_web_view_get_uri(void *web_view);
extern void *webkit_user_script_new(
    const char *source,
    int32_t injected_frames,
    int32_t injection_time,
    const char *const *allow_list,
    const char *const *block_list
);
extern void webkit_user_script_unref(void *user_script);
extern void webkit_user_content_manager_add_script(void *manager, void *script);
extern void webkit_user_content_manager_remove_all_scripts(void *manager);
extern void webkit_web_view_evaluate_javascript(
    void *web_view,
    const char *script,
    long length,
    const char *world_name,
    const char *source_uri,
    void *cancellable,
    void *callback,
    void *user_data
);
extern const char *webkit_uri_scheme_request_get_uri(void *request);
extern void webkit_uri_scheme_request_finish_with_response(void *request, void *response);
extern void webkit_uri_scheme_request_finish_error(void *request, void *error);
extern void *webkit_uri_scheme_response_new(void *input_stream, int64_t stream_length);
extern void webkit_uri_scheme_response_set_status(
    void *response,
    uint32_t status_code,
    const char *reason_phrase
);
extern void webkit_uri_scheme_response_set_content_type(void *response, const char *content_type);
extern void webkit_uri_scheme_response_set_http_headers(void *response, void *headers);
extern void *soup_message_headers_new(int32_t type);
extern void soup_message_headers_append(void *hdrs, const char *name, const char *value);
extern void *g_memory_input_stream_new_from_data(
    const void *data,
    long len,
    void (*destroy)(void *)
);
extern void *g_object_ref(void *object);
extern void g_object_unref(void *object);
extern void g_free(void *mem);
extern char *g_strdup(const char *str);
extern uint32_t g_quark_from_static_string(const char *string);
extern void *g_error_new_literal(uint32_t domain, int32_t code, const char *message);
extern void g_error_free(void *error);
extern int32_t g_signal_handler_is_connected(void *instance, unsigned long handler_id);
extern void g_signal_handler_disconnect(void *instance, unsigned long handler_id);
extern void g_main_context_wakeup(void *context);
extern void gtk_widget_destroy(void *widget);
extern int32_t gtk_show_uri_on_window(
    void *parent,
    const char *uri,
    uint32_t timestamp,
    void *error
);
extern void *webkit_navigation_policy_decision_get_navigation_action(void *decision);
extern void *webkit_navigation_action_get_request(void *navigation);
extern const char *webkit_uri_request_get_uri(void *request);
extern void webkit_policy_decision_use(void *decision);
extern void webkit_policy_decision_ignore(void *decision);

typedef struct vasa_ipc_node {
    struct vasa_ipc_node *next;
    char *msg;
    char *origin;
    uint64_t nav_id;
} vasa_ipc_node_t;

typedef struct vasa_uri_node {
    struct vasa_uri_node *next;
    void *req;
    char *uri;
} vasa_uri_node_t;

typedef struct vasa_nav_node {
    struct vasa_nav_node *next;
    void *decision;
    char *uri;
    int32_t kind;
} vasa_nav_node_t;

typedef struct vasa_script_node {
    struct vasa_script_node *next;
    char *script;
    uint64_t len;
    uint64_t nav_id;
} vasa_script_node_t;

typedef struct {
    vasa_ipc_node_t *ipc_head;
    vasa_ipc_node_t *ipc_tail;
    vasa_uri_node_t *uri_head;
    vasa_uri_node_t *uri_tail;
    vasa_nav_node_t *nav_head;
    vasa_nav_node_t *nav_tail;
    vasa_script_node_t *script_head;
    vasa_script_node_t *script_tail;
    vasa_script_node_t *out_head;
    vasa_script_node_t *out_tail;
    pthread_mutex_t out_lock;
    int32_t out_lock_init;
    void *window;
    void *vbox;
    void *webview;
    void *web_context;
    void *ucm;
    unsigned long destroy_sig_id;
    unsigned long load_sig_id;
    unsigned long fail_sig_id;
    unsigned long msg_sig_id;
    unsigned long policy_sig_id;
    uint64_t nav_id;
    int32_t ref_count;
    int32_t closed;
    int32_t released;
    int32_t close_requested;
    int32_t intercept_nav;
    int32_t load_committed;
    int32_t load_failed;
    int32_t has_ever_committed;
    char ipc_token[65];
} vasa_mbox_t;

static int vasa_fill_random_hex(char out_hex[65]) {
    uint8_t raw[32];
    FILE *f = fopen("/dev/urandom", "rb");
    if (f == NULL) {
        return 0;
    }
    size_t n = fread(raw, 1, sizeof(raw), f);
    fclose(f);
    if (n != sizeof(raw)) {
        return 0;
    }
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(raw); i++) {
        out_hex[i * 2] = hex[(raw[i] >> 4) & 0x0f];
        out_hex[i * 2 + 1] = hex[raw[i] & 0x0f];
    }
    out_hex[64] = '\0';
    return 1;
}

static int32_t vasa_str_len_clamped(const char *s) {
    if (s == NULL) {
        return -1;
    }
    size_t n = strlen(s);
    return n > (size_t)INT32_MAX ? INT32_MAX : (int32_t)n;
}

static int32_t vasa_copy_str_into(const char *s, uint8_t *out, uint64_t cap) {
    if (s == NULL) {
        return 0;
    }
    size_t n = strlen(s);
    size_t limit = (size_t)cap;
    size_t to_copy = n < limit ? n : limit;
    if (out != NULL && to_copy > 0) {
        memcpy(out, s, to_copy);
    }
    return to_copy > (size_t)INT32_MAX ? INT32_MAX : (int32_t)to_copy;
}

static void vasa_clear_ipc(vasa_mbox_t *m) {
    vasa_ipc_node_t *ipc = m->ipc_head;
    m->ipc_head = NULL;
    m->ipc_tail = NULL;
    while (ipc != NULL) {
        vasa_ipc_node_t *next = ipc->next;
        if (ipc->msg != NULL) {
            g_free(ipc->msg);
        }
        if (ipc->origin != NULL) {
            g_free(ipc->origin);
        }
        free(ipc);
        ipc = next;
    }
}

static void vasa_free_script_list(vasa_script_node_t *head) {
    vasa_script_node_t *sc = head;
    while (sc != NULL) {
        vasa_script_node_t *next = sc->next;
        if (sc->script != NULL) {
            free(sc->script);
        }
        free(sc);
        sc = next;
    }
}

static void vasa_clear_scripts(vasa_mbox_t *m) {
    vasa_script_node_t *sc = m->script_head;
    m->script_head = NULL;
    m->script_tail = NULL;
    vasa_free_script_list(sc);
}

static void vasa_clear_navs(vasa_mbox_t *m) {
    vasa_nav_node_t *nv = m->nav_head;
    m->nav_head = NULL;
    m->nav_tail = NULL;
    while (nv != NULL) {
        vasa_nav_node_t *next = nv->next;
        if (nv->decision != NULL) {
            webkit_policy_decision_ignore(nv->decision);
            g_object_unref(nv->decision);
        }
        if (nv->uri != NULL) {
            g_free(nv->uri);
        }
        free(nv);
        nv = next;
    }
}

static void vasa_finish_uri_error(void *req, int32_t code, const char *message) {
    if (req == NULL) {
        return;
    }
    void *err = g_error_new_literal(g_quark_from_static_string("vasa-uri"), code, message);
    webkit_uri_scheme_request_finish_error(req, err);
    if (err != NULL) {
        g_error_free(err);
    }
}

static void vasa_clear_uris(vasa_mbox_t *m) {
    vasa_uri_node_t *uri = m->uri_head;
    m->uri_head = NULL;
    m->uri_tail = NULL;
    while (uri != NULL) {
        vasa_uri_node_t *next = uri->next;
        if (uri->req != NULL) {
            vasa_finish_uri_error(uri->req, 6, "WebView session closed");
            g_object_unref(uri->req);
        }
        if (uri->uri != NULL) {
            g_free(uri->uri);
        }
        free(uri);
        uri = next;
    }
}

static void vasa_mbox_release(vasa_mbox_t *m) {
    if (m == NULL) {
        return;
    }
    int32_t remaining = __atomic_sub_fetch(&m->ref_count, 1, __ATOMIC_ACQ_REL);
    if (remaining > 0) {
        return;
    }
    vasa_clear_ipc(m);
    vasa_clear_uris(m);
    vasa_clear_navs(m);
    vasa_clear_scripts(m);
    if (m->out_lock_init) {
        pthread_mutex_lock(&m->out_lock);
        vasa_script_node_t *out_nodes = m->out_head;
        m->out_head = NULL;
        m->out_tail = NULL;
        pthread_mutex_unlock(&m->out_lock);
        vasa_free_script_list(out_nodes);
    }
    if (m->out_head != NULL) {
        vasa_free_script_list(m->out_head);
        m->out_head = NULL;
        m->out_tail = NULL;
    }
    if (m->out_lock_init) {
        pthread_mutex_destroy(&m->out_lock);
        m->out_lock_init = 0;
    }
    free(m);
}

static void vasa_mbox_destroy_notify(void *data) {
    vasa_mbox_release((vasa_mbox_t *)data);
}

static void vasa_mbox_closure_notify(void *data, void *closure) {
    (void)closure;
    vasa_mbox_release((vasa_mbox_t *)data);
}

static size_t vasa_bounded_strlen(const char *s, size_t max_len) {
    size_t n = 0;
    while (n < max_len && s[n] != '\0') {
        n++;
    }
    return n;
}

static char vasa_ascii_lower_char(unsigned char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return (char)c;
}

static int32_t vasa_ascii_starts_with_ci(const char *s, const char *lower_prefix, size_t prefix_len) {
    for (size_t i = 0; i < prefix_len; i++) {
        if (s[i] == '\0' || vasa_ascii_lower_char((unsigned char)s[i]) != lower_prefix[i]) {
            return 0;
        }
    }
    return 1;
}

static int32_t vasa_valid_port(const char *port, size_t len) {
    if (len == 0 || len > 5) {
        return 0;
    }
    uint32_t val = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)port[i];
        if (c < '0' || c > '9') {
            return 0;
        }
        val = val * 10u + (uint32_t)(c - '0');
    }
    return val >= 1u && val <= 65535u;
}

static void vasa_flush_scripts(vasa_mbox_t *m) {
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE) || m->webview == NULL) {
        return;
    }
    vasa_script_node_t *cur = m->script_head;
    m->script_head = NULL;
    m->script_tail = NULL;
    while (cur != NULL) {
        vasa_script_node_t *next = cur->next;
        if (cur->script != NULL && (cur->nav_id == 0 || cur->nav_id == m->nav_id)) {
            webkit_web_view_evaluate_javascript(
                m->webview,
                cur->script,
                (long)cur->len,
                NULL,
                NULL,
                NULL,
                NULL,
                NULL
            );
        }
        if (cur->script != NULL) {
            free(cur->script);
        }
        free(cur);
        cur = next;
    }
}

static void vasa_on_window_destroy(void *widget, void *data) {
    (void)widget;
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (m != NULL) {
        __atomic_store_n(&m->closed, 1, __ATOMIC_RELEASE);
        m->window = NULL;
        m->vbox = NULL;
        m->webview = NULL;
        m->ucm = NULL;
        m->destroy_sig_id = 0;
        m->load_sig_id = 0;
        m->fail_sig_id = 0;
        m->msg_sig_id = 0;
        m->policy_sig_id = 0;
    }
}

static int32_t vasa_is_safe_external_uri_c(const char *uri) {
    if (uri == NULL || uri[0] == '\0') {
        return 0;
    }
    size_t len = strlen(uri);
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)uri[i];
        if (c <= ' ' || c >= 0x7f) {
            return 0;
        }
    }
    size_t auth_offset = 0;
    if (vasa_ascii_starts_with_ci(uri, "http://", 7)) {
        auth_offset = 7;
    } else if (vasa_ascii_starts_with_ci(uri, "https://", 8)) {
        auth_offset = 8;
    } else if (vasa_ascii_starts_with_ci(uri, "mailto:", 7)) {
        const char *rest = uri + 7;
        size_t rlen = len - 7;
        if (rlen == 0 || rest[0] == '/' || rest[0] == '?') {
            return 0;
        }
        size_t recip_len = rlen;
        for (size_t i = 0; i < rlen; i++) {
            if (rest[i] == '?') {
                recip_len = i;
                break;
            }
        }
        for (size_t i = 0; i < recip_len; i++) {
            if (rest[i] == '@') {
                return (i > 0 && i + 1 < recip_len) ? 1 : 0;
            }
        }
        return 0;
    } else {
        return 0;
    }

    const char *auth = uri + auth_offset;
    size_t rem = len - auth_offset;
    size_t auth_len = rem;
    for (size_t i = 0; i < rem; i++) {
        char ch = auth[i];
        if (ch == '/' || ch == '?' || ch == '#') {
            auth_len = i;
            break;
        }
    }
    if (auth_len == 0) {
        return 0;
    }
    for (size_t i = 0; i < auth_len; i++) {
        char ch = auth[i];
        if (ch == '@' || ch == '\\' || ch == '%') {
            return 0;
        }
    }
    if (auth[0] == '[') {
        size_t bracket = auth_len;
        for (size_t i = 1; i < auth_len; i++) {
            if (auth[i] == ']') {
                bracket = i;
                break;
            }
        }
        if (bracket == auth_len || bracket <= 1) {
            return 0;
        }
        if (bracket + 1 == auth_len) {
            return 1;
        }
        if (auth[bracket + 1] != ':') {
            return 0;
        }
        return vasa_valid_port(auth + bracket + 2, auth_len - (bracket + 2));
    }
    for (size_t i = 0; i < auth_len; i++) {
        if (auth[i] == ':') {
            if (i == 0) {
                return 0;
            }
            return vasa_valid_port(auth + i + 1, auth_len - (i + 1));
        }
    }
    return 1;
}

static int32_t vasa_on_decide_policy(
    void *webview,
    void *decision,
    int32_t policy_type,
    void *data
) {
    (void)webview;
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE)
        || !m->intercept_nav || decision == NULL) {
        return 0;
    }
    // 0 == NAVIGATION_ACTION, 1 == NEW_WINDOW_ACTION; ignore RESPONSE (2).
    if (policy_type != 0 && policy_type != 1) {
        return 0;
    }
    void *action = webkit_navigation_policy_decision_get_navigation_action(decision);
    if (action == NULL) {
        return 0;
    }
    void *req = webkit_navigation_action_get_request(action);
    if (req == NULL) {
        return 0;
    }
    const char *raw_uri = webkit_uri_request_get_uri(req);
    if (raw_uri == NULL) {
        return 0;
    }
    char *uri_copy = g_strdup(raw_uri);
    vasa_nav_node_t *node = (vasa_nav_node_t *)calloc(1, sizeof(vasa_nav_node_t));
    if (uri_copy == NULL || node == NULL) {
        if (uri_copy != NULL) {
            g_free(uri_copy);
        }
        if (node != NULL) {
            free(node);
        }
        return 0;
    }
    node->next = NULL;
    node->decision = g_object_ref(decision);
    node->uri = uri_copy;
    node->kind = policy_type;
    if (m->nav_tail != NULL) {
        m->nav_tail->next = node;
    } else {
        m->nav_head = node;
    }
    m->nav_tail = node;
    return 1;
}

static void vasa_on_load_changed(void *webview, int32_t load_event, void *data) {
    (void)webview;
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE)) {
        return;
    }
    if (load_event == 0) {
        m->load_committed = 0;
        m->load_failed = 0;
        if (m->has_ever_committed) {
            m->nav_id++;
            vasa_clear_scripts(m);
        }
    } else if (load_event == 2) {
        if (!m->load_failed) {
            m->load_committed = 1;
            m->has_ever_committed = 1;
            vasa_flush_scripts(m);
        }
    } else if (load_event == 3) {
        if (!m->load_failed && m->load_committed) {
            vasa_flush_scripts(m);
        }
    }
}

static int32_t vasa_on_load_failed(
    void *webview,
    int32_t load_event,
    const char *failing_uri,
    void *error,
    void *data
) {
    (void)webview;
    (void)load_event;
    (void)failing_uri;
    (void)error;
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (m != NULL) {
        m->load_failed = 1;
        m->load_committed = 0;
        vasa_clear_scripts(m);
    }
    return 0;
}

static void vasa_on_script_message(void *manager, void *js_result, void *data) {
    (void)manager;
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE) || js_result == NULL) {
        return;
    }
    void *val = webkit_javascript_result_get_js_value(js_result);
    if (val == NULL || !jsc_value_is_string(val)) {
        return;
    }
    char *str = jsc_value_to_string(val);
    if (str == NULL) {
        return;
    }
    size_t tok_len = strlen(m->ipc_token);
    size_t str_len = strlen(str);
    if (tok_len == 0 || str_len <= tok_len || strncmp(str, m->ipc_token, tok_len) != 0 || str[tok_len] != ':') {
        g_free(str);
        return;
    }
    char *payload = g_strdup(str + tok_len + 1);
    g_free(str);
    if (payload == NULL) {
        return;
    }
    const char *raw_uri = m->webview != NULL ? webkit_web_view_get_uri(m->webview) : NULL;
    char *origin = g_strdup(raw_uri != NULL ? raw_uri : "");
    if (origin == NULL) {
        g_free(payload);
        return;
    }
    vasa_ipc_node_t *node = (vasa_ipc_node_t *)calloc(1, sizeof(vasa_ipc_node_t));
    if (node == NULL) {
        g_free(payload);
        g_free(origin);
        return;
    }
    node->next = NULL;
    node->msg = payload;
    node->origin = origin;
    node->nav_id = m->nav_id;
    if (m->ipc_tail != NULL) {
        m->ipc_tail->next = node;
    } else {
        m->ipc_head = node;
    }
    m->ipc_tail = node;
}

static void vasa_on_uri_scheme(void *request, void *data) {
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (request == NULL) {
        return;
    }
    const char *raw_uri = webkit_uri_scheme_request_get_uri(request);
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE) || raw_uri == NULL) {
        vasa_finish_uri_error(request, 1, "unavailable");
        return;
    }
    char *uri_copy = g_strdup(raw_uri);
    vasa_uri_node_t *node = (vasa_uri_node_t *)calloc(1, sizeof(vasa_uri_node_t));
    if (uri_copy == NULL || node == NULL) {
        if (uri_copy != NULL) {
            g_free(uri_copy);
        }
        if (node != NULL) {
            free(node);
        }
        vasa_finish_uri_error(request, 2, "out of memory");
        return;
    }
    node->next = NULL;
    node->req = g_object_ref(request);
    node->uri = uri_copy;
    if (m->uri_tail != NULL) {
        m->uri_tail->next = node;
    } else {
        m->uri_head = node;
    }
    m->uri_tail = node;
}

void *vasa_mbox_new(void *window, void *vbox, void *webview, void *web_context, void *ucm) {
    vasa_mbox_t *m = (vasa_mbox_t *)calloc(1, sizeof(vasa_mbox_t));
    if (m == NULL) {
        return NULL;
    }
    if (!vasa_fill_random_hex(m->ipc_token)) {
        free(m);
        return NULL;
    }
    if (pthread_mutex_init(&m->out_lock, NULL) != 0) {
        free(m);
        return NULL;
    }
    m->out_lock_init = 1;
    m->window = window;
    m->vbox = vbox;
    m->webview = webview;
    m->web_context = web_context;
    m->ucm = ucm;
    m->nav_id = 1;
    m->ref_count = 1;
    m->closed = 0;
    m->released = 0;
    m->close_requested = 0;
    m->intercept_nav = 0;
    m->load_committed = 0;
    m->load_failed = 0;
    m->has_ever_committed = 0;
    return m;
}

void vasa_mbox_retain(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    int32_t cur = __atomic_load_n(&m->ref_count, __ATOMIC_RELAXED);
    while (cur > 0 && cur < INT32_MAX) {
        if (__atomic_compare_exchange_n(&m->ref_count, &cur, cur + 1, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
            return;
        }
    }
}

void vasa_mbox_release_ref(void *mbox) {
    vasa_mbox_release((vasa_mbox_t *)mbox);
}

int32_t vasa_mbox_set_init_script(
    void *mbox,
    const char *script,
    const char *allow_patterns_nl
) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE) || m->ucm == NULL || script == NULL) {
        return 0;
    }
    char **allow_vec = NULL;
    char *pat_buf = NULL;
    size_t count = 0;
    if (allow_patterns_nl != NULL) {
        size_t plen = strlen(allow_patterns_nl);
        pat_buf = (char *)malloc(plen + 1);
        if (pat_buf == NULL) {
            return 0;
        }
        memcpy(pat_buf, allow_patterns_nl, plen + 1);
        size_t cap = 4;
        allow_vec = (char **)calloc(cap, sizeof(char *));
        if (allow_vec == NULL) {
            free(pat_buf);
            return 0;
        }
        char *cur = pat_buf;
        while (*cur != '\0') {
            char *nl = strchr(cur, '\n');
            if (nl != NULL) {
                *nl = '\0';
            }
            if (cur[0] != '\0') {
                if (count + 2 > cap) {
                    size_t next_cap = cap * 2;
                    char **grown = (char **)realloc(allow_vec, next_cap * sizeof(char *));
                    if (grown == NULL) {
                        free(allow_vec);
                        free(pat_buf);
                        return 0;
                    }
                    allow_vec = grown;
                    cap = next_cap;
                }
                allow_vec[count++] = cur;
            }
            if (nl == NULL) {
                break;
            }
            cur = nl + 1;
        }
        allow_vec[count] = NULL;
        if (count == 0) {
            webkit_user_content_manager_remove_all_scripts(m->ucm);
            free(allow_vec);
            free(pat_buf);
            return 1;
        }
    }
    // WEBKIT_USER_CONTENT_INJECT_TOP_FRAME == 1, WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START == 0.
    void *us = webkit_user_script_new(
        script,
        1,
        0,
        (const char *const *)allow_vec,
        NULL
    );
    if (allow_vec != NULL) {
        free(allow_vec);
    }
    if (pat_buf != NULL) {
        free(pat_buf);
    }
    if (us == NULL) {
        return 0;
    }
    webkit_user_content_manager_remove_all_scripts(m->ucm);
    webkit_user_content_manager_add_script(m->ucm, us);
    webkit_user_script_unref(us);
    return 1;
}

void vasa_mbox_set_signals(
    void *mbox,
    unsigned long destroy_id,
    unsigned long load_id,
    unsigned long fail_id,
    unsigned long msg_id,
    unsigned long policy_id
) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    m->destroy_sig_id = destroy_id;
    m->load_sig_id = load_id;
    m->fail_sig_id = fail_id;
    m->msg_sig_id = msg_id;
    m->policy_sig_id = policy_id;
}

void vasa_mbox_set_nav_intercept(void *mbox, int32_t enabled) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m != NULL) {
        m->intercept_nav = enabled != 0 ? 1 : 0;
    }
}

static void vasa_disconnect_if_connected(void *instance, unsigned long *sig_id) {
    if (instance != NULL && *sig_id != 0) {
        unsigned long id = *sig_id;
        *sig_id = 0;
        if (g_signal_handler_is_connected(instance, id)) {
            g_signal_handler_disconnect(instance, id);
        }
    }
}

void vasa_mbox_free(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    int32_t already_released = __atomic_exchange_n(&m->released, 1, __ATOMIC_ACQ_REL);
    if (already_released) {
        return;
    }
    __atomic_store_n(&m->closed, 1, __ATOMIC_RELEASE);

    vasa_clear_ipc(m);
    vasa_clear_uris(m);
    vasa_clear_navs(m);
    vasa_clear_scripts(m);
    if (m->out_lock_init) {
        pthread_mutex_lock(&m->out_lock);
        vasa_script_node_t *out_nodes = m->out_head;
        m->out_head = NULL;
        m->out_tail = NULL;
        pthread_mutex_unlock(&m->out_lock);
        vasa_free_script_list(out_nodes);
    }

    if (m->window != NULL) {
        vasa_disconnect_if_connected(m->ucm, &m->msg_sig_id);
        vasa_disconnect_if_connected(m->webview, &m->policy_sig_id);
        vasa_disconnect_if_connected(m->webview, &m->load_sig_id);
        vasa_disconnect_if_connected(m->webview, &m->fail_sig_id);
        vasa_disconnect_if_connected(m->window, &m->destroy_sig_id);
        void *win = m->window;
        m->window = NULL;
        m->vbox = NULL;
        m->webview = NULL;
        m->ucm = NULL;
        gtk_widget_destroy(win);
    }
    if (m->web_context != NULL) {
        void *ctx = m->web_context;
        m->web_context = NULL;
        g_object_unref(ctx);
    }
    vasa_mbox_release(m);
}

int32_t vasa_mbox_copy_token(const void *mbox, uint8_t *out, uint64_t cap) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    return vasa_copy_str_into(m->ipc_token, out, cap);
}

void *vasa_mbox_webview(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE)) {
        return NULL;
    }
    return m->webview;
}

int32_t vasa_mbox_closed(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    return m != NULL ? __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE) : 1;
}

int32_t vasa_mbox_current_uri_len(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE) || m->webview == NULL) {
        return 0;
    }
    const char *uri = webkit_web_view_get_uri(m->webview);
    return uri != NULL ? vasa_str_len_clamped(uri) : 0;
}

int32_t vasa_mbox_copy_current_uri(const void *mbox, uint8_t *out, uint64_t cap) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE) || m->webview == NULL) {
        return 0;
    }
    const char *uri = webkit_web_view_get_uri(m->webview);
    return uri != NULL ? vasa_copy_str_into(uri, out, cap) : 0;
}

int32_t vasa_mbox_peek_len(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->ipc_head == NULL) {
        return -1;
    }
    return vasa_str_len_clamped(m->ipc_head->msg);
}

uint64_t vasa_mbox_peek_nav_id(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->ipc_head == NULL) {
        return 0;
    }
    return m->ipc_head->nav_id;
}

int32_t vasa_mbox_peek_origin_len(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->ipc_head == NULL) {
        return -1;
    }
    return vasa_str_len_clamped(m->ipc_head->origin != NULL ? m->ipc_head->origin : "");
}

int32_t vasa_mbox_copy_origin(const void *mbox, uint8_t *out, uint64_t cap) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->ipc_head == NULL) {
        return -1;
    }
    return vasa_copy_str_into(m->ipc_head->origin, out, cap);
}

int32_t vasa_mbox_pop_into(void *mbox, uint8_t *out, uint64_t cap) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || m->ipc_head == NULL) {
        return -1;
    }
    vasa_ipc_node_t *node = m->ipc_head;
    m->ipc_head = node->next;
    if (m->ipc_head == NULL) {
        m->ipc_tail = NULL;
    }
    int32_t copied = vasa_copy_str_into(node->msg, out, cap);
    if (node->msg != NULL) {
        g_free(node->msg);
    }
    if (node->origin != NULL) {
        g_free(node->origin);
    }
    free(node);
    return copied;
}

int32_t vasa_mbox_peek_uri_len(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->uri_head == NULL) {
        return -1;
    }
    return vasa_str_len_clamped(m->uri_head->uri);
}

int32_t vasa_mbox_peek_uri_into(const void *mbox, uint8_t *out, uint64_t cap) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->uri_head == NULL) {
        return -1;
    }
    return vasa_copy_str_into(m->uri_head->uri, out, cap);
}

static void *vasa_pop_uri_req(vasa_mbox_t *m) {
    if (m == NULL || m->uri_head == NULL) {
        return NULL;
    }
    vasa_uri_node_t *node = m->uri_head;
    m->uri_head = node->next;
    if (m->uri_head == NULL) {
        m->uri_tail = NULL;
    }
    void *req = node->req;
    if (node->uri != NULL) {
        g_free(node->uri);
    }
    free(node);
    return req;
}

void vasa_mbox_reject_uri(void *mbox, const char *message) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    void *req = vasa_pop_uri_req(m);
    if (req == NULL) {
        return;
    }
    vasa_finish_uri_error(req, 7, message != NULL ? message : "bad URI request");
    g_object_unref(req);
}

void vasa_mbox_reply_uri(
    void *mbox,
    uint16_t status,
    const char *mime,
    const uint8_t *body,
    uint64_t len
) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    void *req = vasa_pop_uri_req(m);
    if (req == NULL) {
        return;
    }
    if ((body == NULL && len > 0) || len > (uint64_t)INT32_MAX) {
        vasa_finish_uri_error(req, 8, "invalid asset response buffer");
        g_object_unref(req);
        return;
    }

    size_t alloc_sz = len > 0 ? (size_t)len : 1;
    uint8_t *copy = (uint8_t *)malloc(alloc_sz);
    if (copy == NULL) {
        vasa_finish_uri_error(req, 3, "out of memory");
        g_object_unref(req);
        return;
    }
    if (len > 0) {
        memcpy(copy, body, (size_t)len);
    } else {
        copy[0] = 0;
    }
    void *stream = g_memory_input_stream_new_from_data(copy, (long)len, free);
    if (stream == NULL) {
        free(copy);
        vasa_finish_uri_error(req, 4, "stream alloc failed");
        g_object_unref(req);
        return;
    }
    void *resp = webkit_uri_scheme_response_new(stream, (int64_t)len);
    if (resp == NULL) {
        g_object_unref(stream);
        vasa_finish_uri_error(req, 5, "response alloc failed");
        g_object_unref(req);
        return;
    }
    webkit_uri_scheme_response_set_status(resp, (uint32_t)status, NULL);
    webkit_uri_scheme_response_set_content_type(
        resp,
        mime != NULL ? mime : "application/octet-stream"
    );
    // 1 == SOUP_MESSAGE_HEADERS_RESPONSE; transfer-ownership=full into WebKitURISchemeResponse.
    void *hdrs = soup_message_headers_new(1);
    if (hdrs != NULL) {
        soup_message_headers_append(hdrs, "X-Content-Type-Options", "nosniff");
        soup_message_headers_append(hdrs, "Cross-Origin-Resource-Policy", "same-origin");
        webkit_uri_scheme_response_set_http_headers(resp, hdrs);
    }
    webkit_uri_scheme_request_finish_with_response(req, resp);
    g_object_unref(resp);
    g_object_unref(stream);
    g_object_unref(req);
}

void vasa_mbox_eval_js_for_nav(
    void *mbox,
    uint64_t expected_nav_id,
    const char *script,
    uint64_t len
) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE) || m->webview == NULL || script == NULL) {
        return;
    }
    if (len > (uint64_t)INT32_MAX) {
        return;
    }
    len = (uint64_t)vasa_bounded_strlen(script, (size_t)len);
    if (expected_nav_id != 0 && m->nav_id != expected_nav_id) {
        return;
    }
    if (m->load_committed) {
        webkit_web_view_evaluate_javascript(
            m->webview,
            script,
            (long)len,
            NULL,
            NULL,
            NULL,
            NULL,
            NULL
        );
        return;
    }
    // Never buffer navigation-bound IPC replies across uncommitted loads.
    if (expected_nav_id != 0) {
        return;
    }
    char *copy = (char *)malloc((size_t)len + 1);
    vasa_script_node_t *node = (vasa_script_node_t *)calloc(1, sizeof(vasa_script_node_t));
    if (copy == NULL || node == NULL) {
        if (copy != NULL) {
            free(copy);
        }
        if (node != NULL) {
            free(node);
        }
        return;
    }
    if (len > 0) {
        memcpy(copy, script, (size_t)len);
    }
    copy[len] = '\0';
    node->next = NULL;
    node->script = copy;
    node->len = len;
    node->nav_id = m->nav_id;
    if (m->script_tail != NULL) {
        m->script_tail->next = node;
    } else {
        m->script_head = node;
    }
    m->script_tail = node;
}

int32_t vasa_mbox_peek_nav_len(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->nav_head == NULL) {
        return -1;
    }
    return vasa_str_len_clamped(m->nav_head->uri);
}

int32_t vasa_mbox_peek_nav_kind(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->nav_head == NULL) {
        return -1;
    }
    return m->nav_head->kind;
}

int32_t vasa_mbox_peek_nav_into(const void *mbox, uint8_t *out, uint64_t cap) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->nav_head == NULL) {
        return -1;
    }
    return vasa_copy_str_into(m->nav_head->uri, out, cap);
}

void vasa_mbox_resolve_nav(void *mbox, int32_t decision_code) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || m->nav_head == NULL) {
        return;
    }
    vasa_nav_node_t *node = m->nav_head;
    m->nav_head = node->next;
    if (m->nav_head == NULL) {
        m->nav_tail = NULL;
    }
    if (node->decision != NULL) {
        if (decision_code == 0) {
            webkit_policy_decision_use(node->decision);
        } else {
            if (decision_code == 2 && m->window != NULL && node->uri != NULL
                && vasa_is_safe_external_uri_c(node->uri)) {
                (void)gtk_show_uri_on_window(m->window, node->uri, 0u, NULL);
            }
            webkit_policy_decision_ignore(node->decision);
        }
        g_object_unref(node->decision);
    }
    if (node->uri != NULL) {
        g_free(node->uri);
    }
    free(node);
}

void vasa_mbox_eval_js(void *mbox, const char *script, uint64_t len) {
    vasa_mbox_eval_js_for_nav(mbox, 0, script, len);
}

int32_t vasa_mbox_emit_js_async(void *mbox, const char *script, uint64_t len) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || !m->out_lock_init || script == NULL || len > (uint64_t)INT32_MAX) {
        return 0;
    }
    if (__atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE)) {
        return 0;
    }
    len = (uint64_t)vasa_bounded_strlen(script, (size_t)len);
    char *copy = (char *)malloc((size_t)len + 1);
    vasa_script_node_t *node = (vasa_script_node_t *)calloc(1, sizeof(vasa_script_node_t));
    if (copy == NULL || node == NULL) {
        if (copy != NULL) {
            free(copy);
        }
        if (node != NULL) {
            free(node);
        }
        return 0;
    }
    if (len > 0) {
        memcpy(copy, script, (size_t)len);
    }
    copy[len] = '\0';
    node->next = NULL;
    node->script = copy;
    node->len = len;
    node->nav_id = 0;

    pthread_mutex_lock(&m->out_lock);
    int32_t inactive = __atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE)
        || m->close_requested;
    if (!inactive) {
        if (m->out_tail != NULL) {
            m->out_tail->next = node;
        } else {
            m->out_head = node;
        }
        m->out_tail = node;
    }
    pthread_mutex_unlock(&m->out_lock);

    if (inactive) {
        free(copy);
        free(node);
        return 0;
    }
    g_main_context_wakeup(NULL);
    return 1;
}

void vasa_mbox_request_close_async(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || !m->out_lock_init || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE)) {
        return;
    }
    pthread_mutex_lock(&m->out_lock);
    m->close_requested = 1;
    pthread_mutex_unlock(&m->out_lock);
    g_main_context_wakeup(NULL);
}

int32_t vasa_mbox_pump_async(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || !m->out_lock_init || __atomic_load_n(&m->released, __ATOMIC_ACQUIRE)) {
        return 1;
    }
    pthread_mutex_lock(&m->out_lock);
    vasa_script_node_t *cur = m->out_head;
    m->out_head = NULL;
    m->out_tail = NULL;
    int32_t close_req = m->close_requested;
    pthread_mutex_unlock(&m->out_lock);

    if (close_req) {
        vasa_free_script_list(cur);
        __atomic_store_n(&m->closed, 1, __ATOMIC_RELEASE);
        return 1;
    }
    while (cur != NULL) {
        vasa_script_node_t *next = cur->next;
        if (cur->script != NULL && !__atomic_load_n(&m->closed, __ATOMIC_ACQUIRE)) {
            vasa_mbox_eval_js(m, cur->script, cur->len);
        }
        if (cur->script != NULL) {
            free(cur->script);
        }
        free(cur);
        cur = next;
    }
    return 0;
}

vasa_gcallback_fn vasa_window_destroy_cb(void) {
    return (vasa_gcallback_fn)vasa_on_window_destroy;
}

vasa_gcallback_fn vasa_script_message_cb(void) {
    return (vasa_gcallback_fn)vasa_on_script_message;
}

vasa_uri_scheme_fn vasa_uri_scheme_cb(void) {
    return vasa_on_uri_scheme;
}

vasa_gcallback_fn vasa_load_changed_cb(void) {
    return (vasa_gcallback_fn)vasa_on_load_changed;
}

vasa_gcallback_fn vasa_load_failed_cb(void) {
    return (vasa_gcallback_fn)vasa_on_load_failed;
}

vasa_gcallback_fn vasa_decide_policy_cb(void) {
    return (vasa_gcallback_fn)vasa_on_decide_policy;
}

vasa_destroy_fn vasa_mbox_destroy_cb(void) {
    return vasa_mbox_destroy_notify;
}

vasa_closure_notify_fn vasa_mbox_closure_cb(void) {
    return vasa_mbox_closure_notify;
}
