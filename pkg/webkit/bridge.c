#include "bridge.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

extern void *webkit_javascript_result_get_js_value(void *js_result);
extern char *jsc_value_to_string(void *value);
extern void g_free(void *mem);

typedef struct vasa_node {
    struct vasa_node *next;
    char *msg;
} vasa_node_t;

typedef struct {
    vasa_node_t *head;
    vasa_node_t *tail;
    void *window;
    void *webview;
    int32_t closed;
} vasa_mbox_t;

static void vasa_on_window_destroy(void *widget, void *data) {
    (void)widget;
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (m != NULL) {
        m->closed = 1;
    }
}

static void vasa_on_script_message(void *manager, void *js_result, void *data) {
    (void)manager;
    vasa_mbox_t *m = (vasa_mbox_t *)data;
    if (m == NULL || js_result == NULL) {
        return;
    }
    void *val = webkit_javascript_result_get_js_value(js_result);
    if (val == NULL) {
        return;
    }
    char *str = jsc_value_to_string(val);
    if (str == NULL) {
        return;
    }
    vasa_node_t *node = (vasa_node_t *)calloc(1, sizeof(vasa_node_t));
    if (node == NULL) {
        g_free(str);
        return;
    }
    node->next = NULL;
    node->msg = str;
    if (m->tail != NULL) {
        m->tail->next = node;
    } else {
        m->head = node;
    }
    m->tail = node;
}

void *vasa_mbox_new(void *window, void *webview) {
    vasa_mbox_t *m = (vasa_mbox_t *)calloc(1, sizeof(vasa_mbox_t));
    if (m == NULL) {
        return NULL;
    }
    m->head = NULL;
    m->tail = NULL;
    m->window = window;
    m->webview = webview;
    m->closed = 0;
    return m;
}

void vasa_mbox_free(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    vasa_node_t *cur = m->head;
    while (cur != NULL) {
        vasa_node_t *next = cur->next;
        if (cur->msg != NULL) {
            g_free(cur->msg);
        }
        free(cur);
        cur = next;
    }
    free(m);
}

void *vasa_mbox_window(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    return m != NULL ? m->window : NULL;
}

void *vasa_mbox_webview(void *mbox) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    return m != NULL ? m->webview : NULL;
}

int32_t vasa_mbox_closed(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    return m != NULL ? m->closed : 1;
}

int32_t vasa_mbox_peek_len(const void *mbox) {
    const vasa_mbox_t *m = (const vasa_mbox_t *)mbox;
    if (m == NULL || m->head == NULL || m->head->msg == NULL) {
        return -1;
    }
    size_t n = strlen(m->head->msg);
    if (n > (size_t)INT32_MAX) {
        return INT32_MAX;
    }
    return (int32_t)n;
}

int32_t vasa_mbox_pop_into(void *mbox, uint8_t *out, uint64_t cap) {
    vasa_mbox_t *m = (vasa_mbox_t *)mbox;
    if (m == NULL || m->head == NULL) {
        return -1;
    }
    vasa_node_t *node = m->head;
    m->head = node->next;
    if (m->head == NULL) {
        m->tail = NULL;
    }
    int32_t copied = 0;
    if (node->msg != NULL) {
        size_t n = strlen(node->msg);
        size_t limit = (size_t)cap;
        size_t to_copy = n < limit ? n : limit;
        if (out != NULL && to_copy > 0) {
            memcpy(out, node->msg, to_copy);
        }
        copied = to_copy > (size_t)INT32_MAX ? INT32_MAX : (int32_t)to_copy;
        g_free(node->msg);
    }
    free(node);
    return copied;
}

vasa_gcallback_fn vasa_window_destroy_cb(void) {
    return (vasa_gcallback_fn)vasa_on_window_destroy;
}

vasa_gcallback_fn vasa_script_message_cb(void) {
    return (vasa_gcallback_fn)vasa_on_script_message;
}
