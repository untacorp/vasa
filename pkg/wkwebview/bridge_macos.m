#import <Cocoa/Cocoa.h>
#import <CoreFoundation/CoreFoundation.h>
#import <WebKit/WebKit.h>

#include "bridge_macos.h"

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

enum {
    VASA_EVT_URI_REQUEST = 1,
    VASA_EVT_NAV_REQUEST = 2,
    VASA_EVT_IPC = 3,
    VASA_EVT_RESIZED = 4,
    VASA_EVT_FOCUSED = 5,
    VASA_EVT_CLOSE_REQUESTED = 6,
    VASA_EVT_DESTROYED = 7,
    VASA_EVT_MOVED = 8,
    VASA_EVT_MINIMIZED = 9,
    VASA_EVT_SCALE_CHANGED = 10
};

typedef struct vasa_wk_ipc_node {
    struct vasa_wk_ipc_node *next;
    char *msg;
    char *origin;
    uint64_t nav_id;
} vasa_wk_ipc_node_t;

typedef struct vasa_wk_uri_node {
    struct vasa_wk_uri_node *next;
    CFTypeRef task;
    char *uri;
    int32_t stopped;
} vasa_wk_uri_node_t;

typedef void (^vasa_wk_nav_handler_t)(WKNavigationActionPolicy);

typedef struct vasa_wk_nav_node {
    struct vasa_wk_nav_node *next;
    CFTypeRef decision_handler;
    char *uri;
    int32_t kind;
} vasa_wk_nav_node_t;

typedef struct vasa_wk_bypass_node {
    struct vasa_wk_bypass_node *next;
    char *uri;
} vasa_wk_bypass_node_t;

typedef struct vasa_wk_loop vasa_wk_loop_t;

typedef struct {
    uint64_t window_id;
    int32_t kind;
    int32_t arg0;
    int32_t arg1;
} vasa_wk_evt_payload_t;

typedef struct vasa_wk_loop_evt {
    struct vasa_wk_loop_evt *next;
    vasa_wk_evt_payload_t payload;
} vasa_wk_loop_evt_t;

@class VasaWKDelegate;

typedef struct {
    vasa_wk_ipc_node_t *ipc_head;
    vasa_wk_ipc_node_t *ipc_tail;
    vasa_wk_uri_node_t *uri_head;
    vasa_wk_uri_node_t *uri_tail;
    vasa_wk_nav_node_t *nav_head;
    vasa_wk_nav_node_t *nav_tail;
    vasa_wk_bypass_node_t *bypass_head;
    vasa_wk_bypass_node_t *bypass_tail;

    char **allow_patterns;
    size_t allow_count;
    int32_t restrict_origins;

    pthread_mutex_t lock;
    int32_t lock_init;

    CFTypeRef window;
    CFTypeRef webview;
    CFTypeRef ucm;
    CFTypeRef delegate;

    vasa_wk_loop_t *loop;
    uint64_t loop_window_id;
    uint64_t handle_id;

    atomic_int ref_count;
    atomic_int closed;
    atomic_int released;
    atomic_int close_requested;
    atomic_int load_committed;
    atomic_uint_fast64_t nav_id;

    int32_t intercept_nav;
    int32_t intercept_close;
    int32_t last_width;
    int32_t last_height;
    int32_t last_focused;
    int32_t last_x;
    int32_t last_y;
    int32_t has_last_pos;
    int32_t last_minimized;
    int32_t last_scale_milli;
    char *current_uri;
    char ipc_token[65];
} vasa_wk_mbox_t;

typedef struct {
    uint64_t id;
    vasa_wk_mbox_t *mbox;
} vasa_wk_loop_slot_t;

struct vasa_wk_loop {
    pthread_mutex_t lock;
    vasa_wk_loop_slot_t *slots;
    size_t slot_count;
    size_t slot_cap;
    vasa_wk_loop_evt_t *evt_head;
    vasa_wk_loop_evt_t *evt_tail;
#define VASA_WK_WIN(m) ((__bridge NSWindow *)((m)->window))
#define VASA_WK_WV(m)  ((__bridge WKWebView *)((m)->webview))
#define VASA_WK_UCM(m) ((__bridge WKUserContentController *)((m)->ucm))
#define VASA_WK_DEL(m) ((__bridge VasaWKDelegate *)((m)->delegate))

    uint64_t next_id;
    atomic_int ref_count;
    atomic_int freed;
};

static pthread_mutex_t g_wk_handle_lock = PTHREAD_MUTEX_INITIALIZER;
typedef struct {
    uint64_t id;
    vasa_wk_mbox_t *mbox;
} vasa_wk_handle_slot_t;
static vasa_wk_handle_slot_t *g_wk_handles = NULL;
static size_t g_wk_handle_count = 0;
static size_t g_wk_handle_cap = 0;
static uint64_t g_wk_next_handle_id = 1;
static int32_t g_wk_nsapp_init = 0;

static void vasa_wk_ensure_nsapp(void) {
    if (g_wk_nsapp_init) {
        return;
    }
    NSApplication *app = [NSApplication sharedApplication];
    if ([app activationPolicy] == NSApplicationActivationPolicyProhibited) {
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
    }
    [app finishLaunching];
    g_wk_nsapp_init = 1;
}

static void vasa_wk_wake_event_loop(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        NSEvent *ev = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                         location:NSZeroPoint
                                    modifierFlags:0
                                        timestamp:0
                                     windowNumber:0
                                          context:nil
                                          subtype:0
                                            data1:0
                                            data2:0];
        if (ev != nil) {
            [NSApp postEvent:ev atStart:NO];
        }
    });
}

static int vasa_wk_fill_random_hex(char out[65]) {
    static const char HEX[] = "0123456789abcdef";
    uint8_t raw[32];
    arc4random_buf(raw, sizeof(raw));
    for (size_t i = 0; i < sizeof(raw); i++) {
        out[i * 2] = HEX[(raw[i] >> 4) & 0x0F];
        out[i * 2 + 1] = HEX[raw[i] & 0x0F];
    }
    out[64] = '\0';
    return 1;
}

static char *vasa_wk_strdup(const char *s) {
    if (s == NULL) {
        return NULL;
    }
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1);
    if (copy != NULL) {
        memcpy(copy, s, len + 1);
    }
    return copy;
}

static size_t vasa_wk_bounded_strlen(const char *s, uint64_t cap) {
    if (s == NULL || cap == 0) {
        return 0;
    }
    size_t lim = cap > (uint64_t)SIZE_MAX ? SIZE_MAX : (size_t)cap;
    size_t n = 0;
    while (n < lim && s[n] != '\0') {
        n++;
    }
    return n;
}

static char *vasa_wk_extract_origin_copy(const char *raw) {
    if (raw == NULL || raw[0] == '\0') {
        return NULL;
    }
    const char *sep = strstr(raw, "://");
    if (sep == NULL || sep == raw) {
        return NULL;
    }
    const char *auth = sep + 3;
    if (auth[0] == '\0' || auth[0] == '/' || auth[0] == '?' || auth[0] == '#') {
        return NULL;
    }
    const char *end = auth;
    while (*end != '\0' && *end != '/' && *end != '?' && *end != '#') {
        if (*end == '@') {
            return NULL;
        }
        end++;
    }
    size_t scheme_len = (size_t)(sep - raw);
    size_t auth_len = (size_t)(end - auth);
    if (auth_len == 0) {
        return NULL;
    }
    char *out = (char *)malloc(scheme_len + 3 + auth_len + 1);
    if (out == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < scheme_len; i++) {
        out[i] = (char)tolower((unsigned char)raw[i]);
    }
    out[scheme_len] = ':';
    out[scheme_len + 1] = '/';
    out[scheme_len + 2] = '/';
    for (size_t i = 0; i < auth_len; i++) {
        out[scheme_len + 3 + i] = (char)tolower((unsigned char)auth[i]);
    }
    out[scheme_len + 3 + auth_len] = '\0';
    return out;
}

static int vasa_wk_strcasecmp(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static int vasa_wk_origin_allowed_locked(const vasa_wk_mbox_t *m, const char *uri) {
    if (!m->restrict_origins) {
        return 1;
    }
    char *norm = vasa_wk_extract_origin_copy(uri);
    if (norm == NULL) {
        return 0;
    }
    int matched = 0;
    for (size_t i = 0; i < m->allow_count; i++) {
        const char *pat = m->allow_patterns[i];
        if (pat == NULL) {
            continue;
        }
        char *pat_orig = vasa_wk_extract_origin_copy(pat);
        if (pat_orig != NULL) {
            if (vasa_wk_strcasecmp(pat_orig, norm) == 0) {
                matched = 1;
            }
            free(pat_orig);
        } else if (vasa_wk_strcasecmp(pat, norm) == 0) {
            matched = 1;
        }
        if (matched) {
            break;
        }
    }
    free(norm);
    return matched;
}

static void vasa_wk_clear_allow_patterns_locked(vasa_wk_mbox_t *m) {
    if (m->allow_patterns != NULL) {
        for (size_t i = 0; i < m->allow_count; i++) {
            free(m->allow_patterns[i]);
        }
        free(m->allow_patterns);
        m->allow_patterns = NULL;
    }
    m->allow_count = 0;
    m->restrict_origins = 0;
}

static void vasa_wk_loop_retain(vasa_wk_loop_t *lp) {
    if (lp != NULL) {
        atomic_fetch_add_explicit(&lp->ref_count, 1, memory_order_relaxed);
    }
}

static void vasa_wk_loop_release(vasa_wk_loop_t *lp) {
    if (lp != NULL && atomic_fetch_sub_explicit(&lp->ref_count, 1, memory_order_acq_rel) == 1) {
        pthread_mutex_destroy(&lp->lock);
        free(lp);
    }
}

static void vasa_wk_loop_push_evt(vasa_wk_mbox_t *m, int32_t kind, int32_t arg0, int32_t arg1) {
    if (m == NULL || m->loop == NULL || m->loop_window_id == 0) {
        return;
    }
    vasa_wk_loop_t *lp = m->loop;
    if (atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return;
    }
    vasa_wk_loop_evt_t *ev = (vasa_wk_loop_evt_t *)calloc(1, sizeof(vasa_wk_loop_evt_t));
    if (ev == NULL) {
        return;
    }
    ev->payload.window_id = m->loop_window_id;
    ev->payload.kind = kind;
    ev->payload.arg0 = arg0;
    ev->payload.arg1 = arg1;

    pthread_mutex_lock(&lp->lock);
    if (lp->evt_tail != NULL) {
        lp->evt_tail->next = ev;
    } else {
        lp->evt_head = ev;
    }
    lp->evt_tail = ev;
    pthread_mutex_unlock(&lp->lock);
}

static int32_t vasa_wk_is_safe_external(NSURL *url) {
    if (url == nil) {
        return 0;
    }
    NSString *scheme = url.scheme.lowercaseString;
    if (scheme == nil) {
        return 0;
    }
    if ([scheme isEqualToString:@"http"] || [scheme isEqualToString:@"https"]) {
        return url.host.length > 0 && url.user == nil && url.password == nil;
    }
    if ([scheme isEqualToString:@"mailto"]) {
        NSString *res = url.resourceSpecifier;
        if (res == nil) {
            return 0;
        }
        NSRange at = [res rangeOfString:@"@"];
        return at.location != NSNotFound && at.location > 0 && (at.location + 1) < res.length;
    }
    return 0;
}

static void vasa_wk_mbox_cancel_pending(vasa_wk_mbox_t *m) {
    @autoreleasepool {
        pthread_mutex_lock(&m->lock);
        vasa_wk_uri_node_t *u_head = m->uri_head;
        m->uri_head = NULL;
        m->uri_tail = NULL;
        vasa_wk_nav_node_t *n_head = m->nav_head;
        m->nav_head = NULL;
        m->nav_tail = NULL;
        while (m->bypass_head != NULL) {
            vasa_wk_bypass_node_t *bp = m->bypass_head;
            m->bypass_head = bp->next;
            free(bp->uri);
            free(bp);
        }
        m->bypass_tail = NULL;
        pthread_mutex_unlock(&m->lock);

        while (u_head != NULL) {
            vasa_wk_uri_node_t *u = u_head;
            u_head = u->next;
            id<WKURLSchemeTask> task = (id<WKURLSchemeTask>)CFBridgingRelease(u->task);
            u->task = NULL;
            if (task != nil && !u->stopped) {
                NSError *err = [NSError errorWithDomain:@"vasa.wkwebview"
                                                   code:NSURLErrorCancelled
                                               userInfo:@{NSLocalizedDescriptionKey: @"WebView closed"}];
                [task didFailWithError:err];
            }
            free(u->uri);
            free(u);
        }
        while (n_head != NULL) {
            vasa_wk_nav_node_t *nv = n_head;
            n_head = nv->next;
            vasa_wk_nav_handler_t handler = (vasa_wk_nav_handler_t)CFBridgingRelease(nv->decision_handler);
            nv->decision_handler = NULL;
            if (handler != nil) {
                handler(WKNavigationActionPolicyCancel);
            }
            free(nv->uri);
            free(nv);
        }
    }
}

static void vasa_wk_mbox_cleanup_queues(vasa_wk_mbox_t *m) {
    vasa_wk_mbox_cancel_pending(m);
    pthread_mutex_lock(&m->lock);
    while (m->ipc_head != NULL) {
        vasa_wk_ipc_node_t *n = m->ipc_head;
        m->ipc_head = n->next;
        free(n->msg);
        free(n->origin);
        free(n);
    }
    m->ipc_tail = NULL;

    vasa_wk_clear_allow_patterns_locked(m);
    free(m->current_uri);
    m->current_uri = NULL;
    pthread_mutex_unlock(&m->lock);
}

static void vasa_wk_mbox_destroy(vasa_wk_mbox_t *m) {
    if (m == NULL) {
        return;
    }
    @autoreleasepool {
        vasa_wk_mbox_cleanup_queues(m);
        if (m->window != NULL) {
            (void)CFBridgingRelease(m->window);
            m->window = NULL;
        }
        if (m->webview != NULL) {
            (void)CFBridgingRelease(m->webview);
            m->webview = NULL;
        }
        if (m->ucm != NULL) {
            (void)CFBridgingRelease(m->ucm);
            m->ucm = NULL;
        }
        if (m->delegate != NULL) {
            (void)CFBridgingRelease(m->delegate);
            m->delegate = NULL;
        }
        if (m->lock_init) {
            pthread_mutex_destroy(&m->lock);
        }
        free(m);
    }
}

void vasa_wk_mbox_retain(void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    int cur = atomic_load_explicit(&m->ref_count, memory_order_acquire);
    while (cur > 0) {
        if (atomic_compare_exchange_weak_explicit(
                &m->ref_count, &cur, cur + 1, memory_order_acq_rel, memory_order_acquire)) {
            return;
        }
    }
}

void vasa_wk_mbox_release_ref(void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    int prev = atomic_fetch_sub_explicit(&m->ref_count, 1, memory_order_acq_rel);
    if (prev == 1) {
        vasa_wk_mbox_destroy(m);
    }
}

static void vasa_wk_loop_remove_and_notify_close(vasa_wk_mbox_t *m);

@interface VasaWKDelegate : NSObject <NSWindowDelegate, WKNavigationDelegate, WKUIDelegate, WKURLSchemeHandler, WKScriptMessageHandler>
@property (nonatomic, assign) vasa_wk_mbox_t *mbox;
@end

@implementation VasaWKDelegate

- (void)detachMbox {
    self.mbox = NULL;
}

- (void)userContentController:(WKUserContentController *)userContentController
      didReceiveScriptMessage:(WKScriptMessage *)message {
    (void)userContentController;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    if (!message.frameInfo.isMainFrame) {
        return;
    }
    if (![message.body isKindOfClass:[NSString class]]) {
        return;
    }
    NSString *raw = (NSString *)message.body;
    const char *cstr = raw.UTF8String;
    if (cstr == NULL) {
        return;
    }
    size_t tok_len = strlen(m->ipc_token);
    size_t raw_len = strlen(cstr);
    if (tok_len == 0 || raw_len <= tok_len || strncmp(cstr, m->ipc_token, tok_len) != 0 || cstr[tok_len] != ':') {
        return;
    }
    NSString *urlStr = nil;
    WKSecurityOrigin *sec = message.frameInfo.securityOrigin;
    if (sec != nil && sec.protocol.length > 0 && sec.host.length > 0) {
        if (sec.port != 0) {
            urlStr = [NSString stringWithFormat:@"%@://%@:%ld", sec.protocol, sec.host, (long)sec.port];
        } else {
            urlStr = [NSString stringWithFormat:@"%@://%@", sec.protocol, sec.host];
        }
    } else if (message.frameInfo.request.URL.absoluteString.length > 0) {
        urlStr = message.frameInfo.request.URL.absoluteString;
    } else {
        urlStr = @"";
    }
    const char *orig_cstr = urlStr.UTF8String ?: "";
    char *msg_copy = vasa_wk_strdup(cstr + tok_len + 1);
    char *orig_copy = vasa_wk_strdup(orig_cstr);
    if (msg_copy == NULL || orig_copy == NULL) {
        free(msg_copy);
        free(orig_copy);
        return;
    }

    vasa_wk_ipc_node_t *node = (vasa_wk_ipc_node_t *)calloc(1, sizeof(vasa_wk_ipc_node_t));
    if (node == NULL) {
        free(msg_copy);
        free(orig_copy);
        return;
    }
    node->msg = msg_copy;
    node->origin = orig_copy;
    node->nav_id = atomic_load_explicit(&m->nav_id, memory_order_acquire);

    pthread_mutex_lock(&m->lock);
    if (!vasa_wk_origin_allowed_locked(m, orig_copy)) {
        pthread_mutex_unlock(&m->lock);
        free(msg_copy);
        free(orig_copy);
        free(node);
        return;
    }
    if (m->ipc_tail != NULL) {
        m->ipc_tail->next = node;
    } else {
        m->ipc_head = node;
    }
    m->ipc_tail = node;
    pthread_mutex_unlock(&m->lock);

    vasa_wk_loop_push_evt(m, VASA_EVT_IPC, 0, 0);
}

- (void)webView:(WKWebView *)webView startURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    (void)webView;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        NSError *err = [NSError errorWithDomain:@"vasa.wkwebview"
                                           code:NSURLErrorCancelled
                                       userInfo:@{NSLocalizedDescriptionKey: @"WebView closed"}];
        [urlSchemeTask didFailWithError:err];
        return;
    }
    const char *uri = urlSchemeTask.request.URL.absoluteString.UTF8String;
    if (uri == NULL) {
        uri = "";
    }
    vasa_wk_uri_node_t *node = (vasa_wk_uri_node_t *)calloc(1, sizeof(vasa_wk_uri_node_t));
    if (node == NULL) {
        NSError *err = [NSError errorWithDomain:@"vasa.wkwebview"
                                           code:NSURLErrorResourceUnavailable
                                       userInfo:@{NSLocalizedDescriptionKey: @"Out of memory"}];
        [urlSchemeTask didFailWithError:err];
        return;
    }
    node->task = CFBridgingRetain(urlSchemeTask);
    node->uri = vasa_wk_strdup(uri);
    if (node->uri == NULL) {
        NSError *err = [NSError errorWithDomain:@"vasa.wkwebview"
                                           code:NSURLErrorResourceUnavailable
                                       userInfo:@{NSLocalizedDescriptionKey: @"Out of memory"}];
        [urlSchemeTask didFailWithError:err];
        if (node->task != NULL) {
            (void)CFBridgingRelease(node->task);
            node->task = NULL;
        }
        free(node);
        return;
    }
    pthread_mutex_lock(&m->lock);
    if (m->uri_tail != NULL) {
        m->uri_tail->next = node;
    } else {
        m->uri_head = node;
    }
    m->uri_tail = node;
    pthread_mutex_unlock(&m->lock);

    vasa_wk_loop_push_evt(m, VASA_EVT_URI_REQUEST, 0, 0);
}

- (void)webView:(WKWebView *)webView stopURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    (void)webView;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL) {
        return;
    }
    pthread_mutex_lock(&m->lock);
    for (vasa_wk_uri_node_t *n = m->uri_head; n != NULL; n = n->next) {
        if (n->task == (__bridge CFTypeRef)urlSchemeTask) {
            n->stopped = 1;
            break;
        }
    }
    pthread_mutex_unlock(&m->lock);
}

- (void)webView:(WKWebView *)webView didStartProvisionalNavigation:(WKNavigation *)navigation {
    (void)webView;
    (void)navigation;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL) {
        return;
    }
    atomic_store_explicit(&m->load_committed, 0, memory_order_release);
    atomic_fetch_add_explicit(&m->nav_id, 1, memory_order_acq_rel);
}

- (void)webView:(WKWebView *)webView didCommitNavigation:(WKNavigation *)navigation {
    (void)navigation;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL) {
        return;
    }
    atomic_fetch_add_explicit(&m->nav_id, 1, memory_order_acq_rel);
    atomic_store_explicit(&m->load_committed, 1, memory_order_release);
    const char *u = webView.URL.absoluteString.UTF8String ?: "";
    pthread_mutex_lock(&m->lock);
    free(m->current_uri);
    m->current_uri = vasa_wk_strdup(u);
    pthread_mutex_unlock(&m->lock);
}

- (void)webView:(WKWebView *)webView
didFailProvisionalNavigation:(WKNavigation *)navigation
      withError:(NSError *)error {
    (void)webView;
    (void)navigation;
    (void)error;
    vasa_wk_mbox_t *m = self.mbox;
    if (m != NULL) {
        atomic_store_explicit(&m->load_committed, 0, memory_order_release);
    }
}

- (void)webView:(WKWebView *)webView
didFailNavigation:(WKNavigation *)navigation
      withError:(NSError *)error {
    (void)webView;
    (void)navigation;
    (void)error;
    vasa_wk_mbox_t *m = self.mbox;
    if (m != NULL) {
        atomic_store_explicit(&m->load_committed, 0, memory_order_release);
    }
}

- (void)webView:(WKWebView *)webView
decidePolicyForNavigationAction:(WKNavigationAction *)navigationAction
                decisionHandler:(void (^)(WKNavigationActionPolicy))decisionHandler {
    (void)webView;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        decisionHandler(WKNavigationActionPolicyCancel);
        return;
    }
    if (navigationAction.targetFrame != nil && !navigationAction.targetFrame.isMainFrame) {
        decisionHandler(WKNavigationActionPolicyAllow);
        return;
    }
    const char *uri = navigationAction.request.URL.absoluteString.UTF8String ?: "";
    pthread_mutex_lock(&m->lock);
    if (m->bypass_head != NULL && m->bypass_head->uri != NULL && strcmp(m->bypass_head->uri, uri) == 0) {
        vasa_wk_bypass_node_t *bp = m->bypass_head;
        m->bypass_head = bp->next;
        if (m->bypass_head == NULL) {
            m->bypass_tail = NULL;
        }
        pthread_mutex_unlock(&m->lock);
        free(bp->uri);
        free(bp);
        decisionHandler(WKNavigationActionPolicyAllow);
        return;
    }
    pthread_mutex_unlock(&m->lock);
    if (!m->intercept_nav) {
        decisionHandler(WKNavigationActionPolicyAllow);
        return;
    }
    vasa_wk_nav_node_t *node = (vasa_wk_nav_node_t *)calloc(1, sizeof(vasa_wk_nav_node_t));
    if (node == NULL) {
        decisionHandler(WKNavigationActionPolicyCancel);
        return;
    }
    node->decision_handler = CFBridgingRetain([decisionHandler copy]);
    node->uri = vasa_wk_strdup(uri);
    node->kind = (navigationAction.targetFrame == nil) ? 1 : 0;

    pthread_mutex_lock(&m->lock);
    if (m->nav_tail != NULL) {
        m->nav_tail->next = node;
    } else {
        m->nav_head = node;
    }
    m->nav_tail = node;
    pthread_mutex_unlock(&m->lock);

    vasa_wk_loop_push_evt(m, VASA_EVT_NAV_REQUEST, node->kind, 0);
}

- (WKWebView *)webView:(WKWebView *)webView
createWebViewWithConfiguration:(WKWebViewConfiguration *)configuration
           forNavigationAction:(WKNavigationAction *)navigationAction
                windowFeatures:(WKWindowFeatures *)windowFeatures {
    (void)configuration;
    (void)windowFeatures;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return nil;
    }
    NSURL *url = navigationAction.request.URL;
    if (!m->intercept_nav) {
        if (url != nil) {
            [webView loadRequest:navigationAction.request];
        }
        return nil;
    }
    const char *uri = url.absoluteString.UTF8String ?: "";
    vasa_wk_nav_node_t *node = (vasa_wk_nav_node_t *)calloc(1, sizeof(vasa_wk_nav_node_t));
    if (node == NULL) {
        return nil;
    }
    __weak WKWebView *weakWv = webView;
    NSURL *capturedUrl = url;
    node->decision_handler = CFBridgingRetain([^(WKNavigationActionPolicy policy) {
        if (policy == WKNavigationActionPolicyAllow && capturedUrl != nil) {
            WKWebView *strongWv = weakWv;
            if (strongWv != nil && self.mbox != NULL && !atomic_load_explicit(&self.mbox->closed, memory_order_acquire)) {
                const char *u = capturedUrl.absoluteString.UTF8String ?: "";
                vasa_wk_bypass_node_t *bp = (vasa_wk_bypass_node_t *)calloc(1, sizeof(vasa_wk_bypass_node_t));
                if (bp != NULL) {
                    bp->uri = vasa_wk_strdup(u);
                    pthread_mutex_lock(&self.mbox->lock);
                    if (self.mbox->bypass_tail != NULL) {
                        self.mbox->bypass_tail->next = bp;
                    } else {
                        self.mbox->bypass_head = bp;
                    }
                    self.mbox->bypass_tail = bp;
                    pthread_mutex_unlock(&self.mbox->lock);
                }
                [strongWv loadRequest:[NSURLRequest requestWithURL:capturedUrl]];
            }
        }
    } copy]);
    node->uri = vasa_wk_strdup(uri);
    node->kind = 1;

    pthread_mutex_lock(&m->lock);
    if (m->nav_tail != NULL) {
        m->nav_tail->next = node;
    } else {
        m->nav_head = node;
    }
    m->nav_tail = node;
    pthread_mutex_unlock(&m->lock);

    vasa_wk_loop_push_evt(m, VASA_EVT_NAV_REQUEST, 1, 0);
    return nil;
}

- (BOOL)windowShouldClose:(NSWindow *)sender {
    (void)sender;
    vasa_wk_mbox_t *m = self.mbox;
    if (m != NULL && m->intercept_close && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
        vasa_wk_loop_push_evt(m, VASA_EVT_CLOSE_REQUESTED, 0, 0);
        return NO;
    }
    return YES;
}

- (void)windowWillClose:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL) {
        return;
    }
    int was_closed = atomic_exchange_explicit(&m->closed, 1, memory_order_acq_rel);
    if (!was_closed) {
        vasa_wk_loop_remove_and_notify_close(m);
    }
    if (m->ucm != NULL) {
        [VASA_WK_UCM(m) removeScriptMessageHandlerForName:@"__vasa"];
    }
    if (m->webview != NULL) {
        VASA_WK_WV(m).navigationDelegate = nil;
        VASA_WK_WV(m).UIDelegate = nil;
    }
    if (m->window != NULL) {
        VASA_WK_WIN(m).delegate = nil;
    }
    vasa_wk_mbox_cancel_pending(m);
}

- (void)windowDidResize:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || m->window == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    NSSize sz = VASA_WK_WIN(m).contentView.bounds.size;
    int32_t w = (int32_t)(sz.width + 0.5);
    int32_t h = (int32_t)(sz.height + 0.5);
    if (w > 0 && h > 0 && (w != m->last_width || h != m->last_height)) {
        m->last_width = w;
        m->last_height = h;
        vasa_wk_loop_push_evt(m, VASA_EVT_RESIZED, w, h);
    }
}

- (void)windowDidBecomeKey:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    if (m->last_focused != 1) {
        m->last_focused = 1;
        vasa_wk_loop_push_evt(m, VASA_EVT_FOCUSED, 1, 0);
    }
}

- (void)windowDidResignKey:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    if (m->last_focused != 0) {
        m->last_focused = 0;
        vasa_wk_loop_push_evt(m, VASA_EVT_FOCUSED, 0, 0);
    }
}

static CGFloat vasa_wk_primary_screen_height(void) {
    NSArray<NSScreen *> *screens = [NSScreen screens];
    if (screens.count > 0) {
        return screens[0].frame.size.height;
    }
    NSScreen *main = [NSScreen mainScreen];
    return main != nil ? main.frame.size.height : 0.0;
}

- (void)windowDidMove:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || m->window == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    NSRect frame = VASA_WK_WIN(m).frame;
    CGFloat screen_h = vasa_wk_primary_screen_height();
    int32_t x = (int32_t)llround(frame.origin.x);
    int32_t y = (screen_h > 0.0)
        ? (int32_t)llround(screen_h - (frame.origin.y + frame.size.height))
        : (int32_t)llround(frame.origin.y);
    if (!m->has_last_pos || x != m->last_x || y != m->last_y) {
        m->has_last_pos = 1;
        m->last_x = x;
        m->last_y = y;
        vasa_wk_loop_push_evt(m, VASA_EVT_MOVED, x, y);
    }
}

- (void)windowDidMiniaturize:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    if (m->last_minimized != 1) {
        m->last_minimized = 1;
        vasa_wk_loop_push_evt(m, VASA_EVT_MINIMIZED, 1, 0);
    }
}

- (void)windowDidDeminiaturize:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    if (m->last_minimized != 0) {
        m->last_minimized = 0;
        vasa_wk_loop_push_evt(m, VASA_EVT_MINIMIZED, 0, 0);
    }
}

- (void)windowDidChangeBackingProperties:(NSNotification *)notification {
    (void)notification;
    vasa_wk_mbox_t *m = self.mbox;
    if (m == NULL || m->window == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return;
    }
    CGFloat s = [VASA_WK_WIN(m) backingScaleFactor];
    if (s <= 0.0) {
        return;
    }
    int32_t milli = (int32_t)llround(s * 1000.0);
    if (milli > 0 && milli != m->last_scale_milli) {
        m->last_scale_milli = milli;
        vasa_wk_loop_push_evt(m, VASA_EVT_SCALE_CHANGED, milli, 0);
    }
}

@end

void *vasa_wk_window_open(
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
) {
    @autoreleasepool {
        if (title == NULL || width <= 0 || height <= 0) {
            return NULL;
        }
        vasa_wk_ensure_nsapp();

        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)calloc(1, sizeof(vasa_wk_mbox_t));
        if (m == NULL) {
            return NULL;
        }
        if (!vasa_wk_fill_random_hex(m->ipc_token)) {
            free(m);
            return NULL;
        }
        if (pthread_mutex_init(&m->lock, NULL) != 0) {
            free(m);
            return NULL;
        }
        m->lock_init = 1;
        atomic_init(&m->ref_count, 1);
        atomic_init(&m->closed, 0);
        atomic_init(&m->released, 0);
        atomic_init(&m->close_requested, 0);
        atomic_init(&m->nav_id, 1);
        m->last_width = width;
        m->last_height = height;
        m->last_focused = visible ? 1 : 0;

        VasaWKDelegate *delegate = [[VasaWKDelegate alloc] init];
        delegate.mbox = m;

        WKUserContentController *ucm = [[WKUserContentController alloc] init];
        [ucm addScriptMessageHandler:delegate name:@"__vasa"];

        WKWebViewConfiguration *config = [[WKWebViewConfiguration alloc] init];
        config.userContentController = ucm;
        if (devtools) {
            [config.preferences setValue:@YES forKey:@"developerExtrasEnabled"];
        }
        [config setURLSchemeHandler:delegate forURLScheme:@"vasa"];

        NSWindowStyleMask mask = decorations
            ? (NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
               | (resizable ? NSWindowStyleMaskResizable : 0))
            : NSWindowStyleMaskBorderless;

        NSRect rect = NSMakeRect(0, 0, (CGFloat)width, (CGFloat)height);
        NSWindow *window = [[NSWindow alloc] initWithContentRect:rect
                                                       styleMask:mask
                                                         backing:NSBackingStoreBuffered
                                                           defer:NO];
        NSString *nsTitle = [NSString stringWithUTF8String:title] ?: @"Vasa";
        [window setTitle:nsTitle];
        [window setReleasedWhenClosed:NO];
        [window center];
        if (min_width > 0 || min_height > 0) {
            [window setContentMinSize:NSMakeSize(
                min_width > 0 ? (CGFloat)min_width : 1.0,
                min_height > 0 ? (CGFloat)min_height : 1.0)];
        }
        [window setDelegate:delegate];

        WKWebView *webview = [[WKWebView alloc] initWithFrame:window.contentView.bounds
                                                configuration:config];
        [webview setAutoresizingMask:(NSViewWidthSizable | NSViewHeightSizable)];
        if (user_agent != NULL && user_agent[0] != '\0') {
            NSString *ua = [NSString stringWithUTF8String:user_agent];
            if (ua != nil) {
                [webview setCustomUserAgent:ua];
            }
        }
        [webview setNavigationDelegate:delegate];
        [webview setUIDelegate:delegate];
        [window setContentView:webview];

        m->window = CFBridgingRetain(window);
        m->webview = CFBridgingRetain(webview);
        m->ucm = CFBridgingRetain(ucm);
        m->delegate = CFBridgingRetain(delegate);
        CGFloat initial_scale = [window backingScaleFactor];
        m->last_scale_milli = initial_scale > 0.0 ? (int32_t)llround(initial_scale * 1000.0) : 1000;

        if (visible) {
            [window makeKeyAndOrderFront:nil];
            [NSApp activateIgnoringOtherApps:YES];
        } else {
            [window orderOut:nil];
        }
        if (fullscreen) {
            [window toggleFullScreen:nil];
        }
        return m;
    }
}

static void vasa_wk_loop_remove_and_notify_close(vasa_wk_mbox_t *m) {
    vasa_wk_loop_t *lp = m->loop;
    uint64_t wid = m->loop_window_id;
    if (lp == NULL || wid == 0) {
        return;
    }
    int push_destroyed = 0;
    int release_loop_ref = 0;
    pthread_mutex_lock(&lp->lock);
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == wid) {
            vasa_wk_mbox_t *slot_mbox = lp->slots[i].mbox;
            lp->slots[i] = lp->slots[lp->slot_count - 1];
            lp->slot_count--;
            if (slot_mbox != NULL) {
                slot_mbox->loop = NULL;
                slot_mbox->loop_window_id = 0;
            }
            release_loop_ref = 1;
            if (!atomic_load_explicit(&lp->freed, memory_order_acquire)) {
                push_destroyed = 1;
            }
            if (slot_mbox != NULL) {
                vasa_wk_mbox_release_ref(slot_mbox);
            }
            break;
        }
    }
    if (push_destroyed) {
        vasa_wk_loop_evt_t *ev = (vasa_wk_loop_evt_t *)calloc(1, sizeof(vasa_wk_loop_evt_t));
        if (ev != NULL) {
            ev->payload.window_id = wid;
            ev->payload.kind = VASA_EVT_DESTROYED;
            if (lp->evt_tail != NULL) {
                lp->evt_tail->next = ev;
            } else {
                lp->evt_head = ev;
            }
            lp->evt_tail = ev;
        }
    }
    pthread_mutex_unlock(&lp->lock);
    if (release_loop_ref) {
        vasa_wk_loop_release(lp);
    }
}

static void vasa_wk_shutdown_widgets(vasa_wk_mbox_t *m) {
    if (m == NULL) {
        return;
    }
    @autoreleasepool {
        atomic_store_explicit(&m->closed, 1, memory_order_release);
        if (m->delegate != NULL) {
            [VASA_WK_DEL(m) detachMbox];
        }
        if (m->ucm != NULL) {
            [VASA_WK_UCM(m) removeAllUserScripts];
            [VASA_WK_UCM(m) removeScriptMessageHandlerForName:@"__vasa"];
        }
        if (m->webview != NULL) {
            VASA_WK_WV(m).navigationDelegate = nil;
            VASA_WK_WV(m).UIDelegate = nil;
        }
        if (m->window != NULL) {
            VASA_WK_WIN(m).delegate = nil;
            [VASA_WK_WIN(m) orderOut:nil];
            [VASA_WK_WIN(m) close];
        }
        vasa_wk_mbox_cancel_pending(m);
    }
}

static void vasa_wk_dispose_released(vasa_wk_mbox_t *m) {
    if (m == NULL) {
        return;
    }
    @autoreleasepool {
        atomic_store_explicit(&m->closed, 1, memory_order_release);
        vasa_wk_loop_remove_and_notify_close(m);
        vasa_wk_shutdown_widgets(m);
        vasa_wk_mbox_release_ref(m);
    }
}

static void vasa_wk_handle_unregister_locked(vasa_wk_mbox_t *m) {
    uint64_t hid = m->handle_id;
    if (hid == 0) {
        return;
    }
    for (size_t i = 0; i < g_wk_handle_count; i++) {
        if (g_wk_handles[i].id == hid) {
            g_wk_handles[i] = g_wk_handles[g_wk_handle_count - 1];
            g_wk_handle_count--;
            break;
        }
    }
    m->handle_id = 0;
}

void vasa_wk_mbox_free(void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    pthread_mutex_lock(&g_wk_handle_lock);
    int already_released = atomic_exchange_explicit(&m->released, 1, memory_order_acq_rel);
    if (!already_released) {
        vasa_wk_handle_unregister_locked(m);
    }
    pthread_mutex_unlock(&g_wk_handle_lock);
    if (!already_released) {
        vasa_wk_dispose_released(m);
    }
}

uint64_t vasa_wk_handle_register(void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return 0;
    }
    pthread_mutex_lock(&g_wk_handle_lock);
    if (atomic_load_explicit(&m->closed, memory_order_acquire)
        || atomic_load_explicit(&m->released, memory_order_acquire)) {
        pthread_mutex_unlock(&g_wk_handle_lock);
        return 0;
    }
    if (m->handle_id != 0) {
        uint64_t existing = m->handle_id;
        pthread_mutex_unlock(&g_wk_handle_lock);
        return existing;
    }
    if (g_wk_handle_count == g_wk_handle_cap) {
        size_t next_cap = g_wk_handle_cap == 0 ? 16 : g_wk_handle_cap * 2;
        vasa_wk_handle_slot_t *grown = (vasa_wk_handle_slot_t *)realloc(
            g_wk_handles, next_cap * sizeof(vasa_wk_handle_slot_t));
        if (grown == NULL) {
            pthread_mutex_unlock(&g_wk_handle_lock);
            return 0;
        }
        g_wk_handles = grown;
        g_wk_handle_cap = next_cap;
    }
    uint64_t hid = g_wk_next_handle_id++;
    if (hid == 0 || hid == UINT64_MAX) {
        hid = 1;
        g_wk_next_handle_id = 2;
    } else if (g_wk_next_handle_id == 0 || g_wk_next_handle_id == UINT64_MAX) {
        g_wk_next_handle_id = 1;
    }
    m->handle_id = hid;
    g_wk_handles[g_wk_handle_count].id = hid;
    g_wk_handles[g_wk_handle_count].mbox = m;
    g_wk_handle_count++;
    pthread_mutex_unlock(&g_wk_handle_lock);
    return hid;
}

void *vasa_wk_handle_mbox(uint64_t handle_id) {
    if (handle_id == 0) {
        return NULL;
    }
    pthread_mutex_lock(&g_wk_handle_lock);
    vasa_wk_mbox_t *found = NULL;
    for (size_t i = 0; i < g_wk_handle_count; i++) {
        if (g_wk_handles[i].id == handle_id) {
            found = g_wk_handles[i].mbox;
            if (found != NULL && atomic_load_explicit(&found->released, memory_order_acquire)) {
                found = NULL;
            }
            break;
        }
    }
    pthread_mutex_unlock(&g_wk_handle_lock);
    return found;
}

int32_t vasa_wk_handle_closed(uint64_t handle_id) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)vasa_wk_handle_mbox(handle_id);
    return vasa_wk_mbox_closed(m);
}

void vasa_wk_handle_close(uint64_t handle_id) {
    if (handle_id == 0) {
        return;
    }
    vasa_wk_mbox_t *m = NULL;
    int should_dispose = 0;
    pthread_mutex_lock(&g_wk_handle_lock);
    for (size_t i = 0; i < g_wk_handle_count; i++) {
        if (g_wk_handles[i].id == handle_id) {
            m = g_wk_handles[i].mbox;
            g_wk_handles[i] = g_wk_handles[g_wk_handle_count - 1];
            g_wk_handle_count--;
            if (m != NULL) {
                m->handle_id = 0;
                should_dispose = (atomic_exchange_explicit(&m->released, 1, memory_order_acq_rel) == 0);
            }
            break;
        }
    }
    pthread_mutex_unlock(&g_wk_handle_lock);
    if (should_dispose) {
        vasa_wk_dispose_released(m);
    }
}

void vasa_wk_mbox_load_html(void *mbox, const char *html) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->webview == NULL || html == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSString *nsHtml = [NSString stringWithUTF8String:html];
        NSURL *base = [NSURL URLWithString:@"vasa://localhost/"];
        if (nsHtml != nil) {
            [VASA_WK_WV(m) loadHTMLString:nsHtml baseURL:base];
        }
    }
}

void vasa_wk_mbox_load_uri(void *mbox, const char *uri) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->webview == NULL || uri == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSString *nsUri = [NSString stringWithUTF8String:uri];
        NSURL *url = nsUri != nil ? [NSURL URLWithString:nsUri] : nil;
        if (url != nil) {
            [VASA_WK_WV(m) loadRequest:[NSURLRequest requestWithURL:url]];
        }
    }
}

void vasa_wk_mbox_set_intercept_close(void *mbox, int32_t enabled) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m != NULL) {
        m->intercept_close = enabled ? 1 : 0;
    }
}

void vasa_wk_mbox_set_title(void *mbox, const char *title) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || title == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSString *ns = [NSString stringWithUTF8String:title];
        if (ns != nil) {
            [VASA_WK_WIN(m) setTitle:ns];
        }
    }
}

void vasa_wk_mbox_set_size(void *mbox, int32_t width, int32_t height) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || width <= 0 || height <= 0 || vasa_wk_mbox_closed(m)) {
            return;
        }
        [VASA_WK_WIN(m) setContentSize:NSMakeSize((CGFloat)width, (CGFloat)height)];
    }
}

void vasa_wk_mbox_set_min_size(void *mbox, int32_t min_width, int32_t min_height) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        CGFloat w = min_width > 0 ? (CGFloat)min_width : 0.0;
        CGFloat h = min_height > 0 ? (CGFloat)min_height : 0.0;
        [VASA_WK_WIN(m) setContentMinSize:NSMakeSize(w, h)];
    }
}

void vasa_wk_mbox_set_resizable(void *mbox, int32_t resizable) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSWindow *win = VASA_WK_WIN(m);
        NSWindowStyleMask mask = win.styleMask;
        if (resizable) {
            mask |= NSWindowStyleMaskResizable;
        } else {
            mask &= ~NSWindowStyleMaskResizable;
        }
        [win setStyleMask:mask];
    }
}

void vasa_wk_mbox_set_decorations(void *mbox, int32_t decorations) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSWindow *win = VASA_WK_WIN(m);
        NSWindowStyleMask mask = win.styleMask;
        if ((mask & NSWindowStyleMaskFullScreen) != 0) {
            return;
        }
        NSString *savedTitle = win.title;
        int is_resizable = (mask & NSWindowStyleMaskResizable) != 0;
        if (decorations) {
            mask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                | (is_resizable ? NSWindowStyleMaskResizable : 0);
        } else {
            mask = NSWindowStyleMaskBorderless | (is_resizable ? NSWindowStyleMaskResizable : 0);
        }
        [win setStyleMask:mask];
        if (decorations && savedTitle != nil) {
            [win setTitle:savedTitle];
        }
    }
}

void vasa_wk_mbox_set_fullscreen(void *mbox, int32_t fullscreen) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSWindow *win = VASA_WK_WIN(m);
        BOOL cur = (win.styleMask & NSWindowStyleMaskFullScreen) != 0;
        if ((fullscreen != 0) != cur) {
            [win toggleFullScreen:nil];
        }
    }
}

void vasa_wk_mbox_set_visible(void *mbox, int32_t visible) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        if (visible) {
            [VASA_WK_WIN(m) makeKeyAndOrderFront:nil];
        } else {
            [VASA_WK_WIN(m) orderOut:nil];
        }
    }
}

void vasa_wk_mbox_set_position(void *mbox, int32_t x, int32_t y) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        CGFloat screen_h = vasa_wk_primary_screen_height();
        CGFloat cocoa_y = (screen_h > 0.0) ? (screen_h - (CGFloat)y) : (CGFloat)y;
        [VASA_WK_WIN(m) setFrameTopLeftPoint:NSMakePoint((CGFloat)x, cocoa_y)];
    }
}

void vasa_wk_mbox_center(void *mbox) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        [VASA_WK_WIN(m) center];
    }
}

void vasa_wk_mbox_minimize(void *mbox) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        [VASA_WK_WIN(m) miniaturize:nil];
    }
}

void vasa_wk_mbox_maximize(void *mbox) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSWindow *win = VASA_WK_WIN(m);
        if (![win isZoomed]) {
            [win zoom:nil];
        }
    }
}

void vasa_wk_mbox_unmaximize(void *mbox) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        NSWindow *win = VASA_WK_WIN(m);
        if ([win isZoomed]) {
            [win zoom:nil];
        }
    }
}

void vasa_wk_mbox_set_always_on_top(void *mbox, int32_t always_on_top) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        [VASA_WK_WIN(m) setLevel:(always_on_top != 0 ? NSFloatingWindowLevel : NSNormalWindowLevel)];
    }
}

static char *vasa_wk_dup_malloc(const char *s) {
    if (s == NULL) {
        return NULL;
    }
    size_t len = strlen(s);
    char *out = (char *)malloc(len + 1);
    if (out == NULL) {
        return NULL;
    }
    if (len > 0) {
        memcpy(out, s, len);
    }
    out[len] = '\0';
    return out;
}

void *vasa_wk_mbox_run_file_dialog(
    void *mbox,
    int32_t action,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filters_spec
) {
    @autoreleasepool {
        if (action < 0 || action > 2) {
            return NULL;
        }
        if (mbox != NULL) {
            vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
            if (m->window == NULL || vasa_wk_mbox_closed(m)) {
                return NULL;
            }
        }
        vasa_wk_ensure_nsapp();
        NSSavePanel *panel = (action == 1) ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
        if (panel == nil) {
            return NULL;
        }
        if (action != 1) {
            NSOpenPanel *op = (NSOpenPanel *)panel;
            op.canChooseFiles = (action == 0);
            op.canChooseDirectories = (action == 2);
            op.allowsMultipleSelection = NO;
            op.canCreateDirectories = (action == 2);
        }
        if (title != NULL && title[0] != '\0') {
            NSString *ns_title = [NSString stringWithUTF8String:title];
            if (ns_title != nil) {
                panel.title = ns_title;
            }
        }
        if (default_dir != NULL && default_dir[0] != '\0') {
            NSString *ns_dir = [NSString stringWithUTF8String:default_dir];
            if (ns_dir != nil) {
                panel.directoryURL = [NSURL fileURLWithPath:ns_dir isDirectory:YES];
            }
        }
        if (action == 1 && default_name != NULL && default_name[0] != '\0') {
            NSString *ns_name = [NSString stringWithUTF8String:default_name];
            if (ns_name != nil) {
                panel.nameFieldStringValue = ns_name;
            }
        }
        if (action != 2 && filters_spec != NULL && filters_spec[0] != '\0') {
            NSMutableArray<NSString *> *exts = [NSMutableArray array];
            NSString *spec = [NSString stringWithUTF8String:filters_spec];
            if (spec != nil) {
                for (NSString *line in [spec componentsSeparatedByString:@"\n"]) {
                    NSRange tab = [line rangeOfString:@"\t"];
                    if (tab.location == NSNotFound) {
                        continue;
                    }
                    NSString *csv = [line substringFromIndex:(tab.location + 1)];
                    for (NSString *ext in [csv componentsSeparatedByString:@","]) {
                        if (ext.length > 0 && ![exts containsObject:ext]) {
                            [exts addObject:ext];
                        }
                    }
                }
            }
            if (exts.count > 0) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                [panel setAllowedFileTypes:exts];
#pragma clang diagnostic pop
            }
        }
        if ([panel runModal] == NSModalResponseOK) {
            NSURL *url = panel.URL;
            if (url != nil && url.path != nil) {
                return vasa_wk_dup_malloc([url.path UTF8String]);
            }
        }
        return NULL;
    }
}

void *vasa_wk_clipboard_read(void) {
    @autoreleasepool {
        vasa_wk_ensure_nsapp();
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        if (pb == nil) {
            return NULL;
        }
        NSString *s = [pb stringForType:NSPasteboardTypeString];
        if (s == nil) {
            return NULL;
        }
        return vasa_wk_dup_malloc([s UTF8String]);
    }
}

int32_t vasa_wk_clipboard_write(const char *text) {
    @autoreleasepool {
        if (text == NULL) {
            return 0;
        }
        vasa_wk_ensure_nsapp();
        NSString *ns = [NSString stringWithUTF8String:text];
        if (ns == nil) {
            return 0;
        }
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        if (pb == nil) {
            return 0;
        }
        [pb clearContents];
        return [pb setString:ns forType:NSPasteboardTypeString] ? 1 : 0;
    }
}

int32_t vasa_wk_owned_str_len(const void *ptr) {
    if (ptr == NULL) {
        return -1;
    }
    size_t len = strlen((const char *)ptr);
    return len > (size_t)INT32_MAX ? INT32_MAX : (int32_t)len;
}

int32_t vasa_wk_owned_str_copy(const void *ptr, uint8_t *out, uint64_t cap) {
    if (ptr == NULL || out == NULL) {
        return -1;
    }
    size_t len = strlen((const char *)ptr);
    size_t n = len < (size_t)cap ? len : (size_t)cap;
    if (n > 0) {
        memcpy(out, ptr, n);
    }
    return n > (size_t)INT32_MAX ? INT32_MAX : (int32_t)n;
}

void vasa_wk_owned_str_free(void *ptr) {
    free(ptr);
}

void vasa_wk_mbox_focus(void *mbox) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || vasa_wk_mbox_closed(m)) {
            return;
        }
        [VASA_WK_WIN(m) makeKeyAndOrderFront:nil];
        [NSApp activateIgnoringOtherApps:YES];
    }
}

int32_t vasa_wk_mbox_get_size(const void *mbox, int32_t *out_w, int32_t *out_h) {
    @autoreleasepool {
        const vasa_wk_mbox_t *m = (const vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->window == NULL || out_w == NULL || out_h == NULL || vasa_wk_mbox_closed(mbox)) {
            return 0;
        }
        NSSize sz = VASA_WK_WIN(m).contentView.bounds.size;
        *out_w = (int32_t)(sz.width + 0.5);
        *out_h = (int32_t)(sz.height + 0.5);
        return 1;
    }
}

int32_t vasa_wk_mbox_set_init_script(
    void *mbox,
    const char *script,
    const char *allow_patterns_nl
) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->ucm == NULL || script == NULL || vasa_wk_mbox_closed(m)) {
            return 0;
        }
        char **allow_vec = NULL;
        size_t count = 0;
        int restrict_flag = 0;
        if (allow_patterns_nl != NULL) {
            restrict_flag = 1;
            char *buf = vasa_wk_strdup(allow_patterns_nl);
            if (buf == NULL) {
                return 0;
            }
            size_t cap = 4;
            allow_vec = (char **)calloc(cap, sizeof(char *));
            if (allow_vec == NULL) {
                free(buf);
                return 0;
            }
            char *cur = buf;
            while (*cur != '\0') {
                char *nl = strchr(cur, '\n');
                if (nl != NULL) {
                    *nl = '\0';
                }
                if (cur[0] != '\0') {
                    if (count == cap) {
                        cap *= 2;
                        char **grown = (char **)realloc(allow_vec, cap * sizeof(char *));
                        if (grown == NULL) {
                            for (size_t i = 0; i < count; i++) {
                                free(allow_vec[i]);
                            }
                            free(allow_vec);
                            free(buf);
                            return 0;
                        }
                        allow_vec = grown;
                    }
                    allow_vec[count] = vasa_wk_strdup(cur);
                    if (allow_vec[count] != NULL) {
                        count++;
                    }
                }
                if (nl == NULL) {
                    break;
                }
                cur = nl + 1;
            }
            free(buf);
        }

        pthread_mutex_lock(&m->lock);
        vasa_wk_clear_allow_patterns_locked(m);
        m->allow_patterns = allow_vec;
        m->allow_count = count;
        m->restrict_origins = restrict_flag;
        pthread_mutex_unlock(&m->lock);

        NSString *nsScript = [NSString stringWithUTF8String:script];
        if (nsScript == nil) {
            return 0;
        }
        [VASA_WK_UCM(m) removeAllUserScripts];
        WKUserScript *userScript = [[WKUserScript alloc]
            initWithSource:nsScript
             injectionTime:WKUserScriptInjectionTimeAtDocumentStart
          forMainFrameOnly:YES];
        [VASA_WK_UCM(m) addUserScript:userScript];
        return 1;
    }
}

void vasa_wk_mbox_set_nav_intercept(void *mbox, int32_t enabled) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m != NULL) {
        m->intercept_nav = enabled ? 1 : 0;
    }
}

int32_t vasa_wk_mbox_peek_nav_len(const void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int32_t r = (m->nav_head != NULL && m->nav_head->uri != NULL) ? (int32_t)strlen(m->nav_head->uri) : -1;
    pthread_mutex_unlock(&m->lock);
    return r;
}

int32_t vasa_wk_mbox_peek_nav_kind(const void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int32_t r = (m->nav_head != NULL) ? m->nav_head->kind : -1;
    pthread_mutex_unlock(&m->lock);
    return r;
}

int32_t vasa_wk_mbox_peek_nav_into(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    if (m->nav_head == NULL || m->nav_head->uri == NULL) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    size_t n = strlen(m->nav_head->uri);
    if (n > (size_t)cap || n > (size_t)INT32_MAX) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    memcpy(out, m->nav_head->uri, n);
    pthread_mutex_unlock(&m->lock);
    return (int32_t)n;
}

void vasa_wk_mbox_resolve_nav(void *mbox, int32_t decision_code) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL) {
            return;
        }
        pthread_mutex_lock(&m->lock);
        vasa_wk_nav_node_t *nv = m->nav_head;
        if (nv != NULL) {
            m->nav_head = nv->next;
            if (m->nav_head == NULL) {
                m->nav_tail = NULL;
            }
        }
        pthread_mutex_unlock(&m->lock);
        if (nv == NULL) {
            return;
        }
        if (decision_code == 2 && nv->uri != NULL) {
            NSString *nsUri = [NSString stringWithUTF8String:nv->uri];
            NSURL *url = nsUri != nil ? [NSURL URLWithString:nsUri] : nil;
            if (vasa_wk_is_safe_external(url)) {
                [[NSWorkspace sharedWorkspace] openURL:url];
            }
        }
        vasa_wk_nav_handler_t handler = (vasa_wk_nav_handler_t)CFBridgingRelease(nv->decision_handler);
        nv->decision_handler = NULL;
        if (handler != nil) {
            WKNavigationActionPolicy p = (decision_code == 0)
                ? WKNavigationActionPolicyAllow
                : WKNavigationActionPolicyCancel;
            handler(p);
        }
        free(nv->uri);
        free(nv);
    }
}

int32_t vasa_wk_mbox_copy_token(const void *mbox, uint8_t *out, uint64_t cap) {
    const vasa_wk_mbox_t *m = (const vasa_wk_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap < 64) {
        return -1;
    }
    memcpy(out, m->ipc_token, 64);
    return 64;
}

int32_t vasa_wk_mbox_closed(const void *mbox) {
    const vasa_wk_mbox_t *m = (const vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return 1;
    }
    return atomic_load_explicit(&m->closed, memory_order_acquire)
        || atomic_load_explicit(&m->released, memory_order_acquire);
}

int32_t vasa_wk_mbox_live(const void *mbox) {
    const vasa_wk_mbox_t *m = (const vasa_wk_mbox_t *)mbox;
    if (m == NULL || vasa_wk_mbox_closed(mbox)) {
        return 0;
    }
    return m->webview != NULL ? 1 : 0;
}

int32_t vasa_wk_mbox_current_uri_len(const void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL || vasa_wk_mbox_closed(mbox)) {
        return 0;
    }
    @autoreleasepool {
        WKWebView *wv = VASA_WK_WV(m);
        if (wv != nil && wv.URL != nil) {
            const char *u = wv.URL.absoluteString.UTF8String;
            if (u != NULL) {
                return (int32_t)strlen(u);
            }
        }
    }
    pthread_mutex_lock(&m->lock);
    int32_t r = (m->current_uri != NULL) ? (int32_t)strlen(m->current_uri) : 0;
    pthread_mutex_unlock(&m->lock);
    return r;
}

int32_t vasa_wk_mbox_copy_current_uri(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0 || vasa_wk_mbox_closed(mbox)) {
        return 0;
    }
    @autoreleasepool {
        const char *u = NULL;
        WKWebView *wv = VASA_WK_WV(m);
        if (wv != nil && wv.URL != nil) {
            u = wv.URL.absoluteString.UTF8String;
        }
        if (u != NULL) {
            size_t n = strlen(u);
            if (n <= (size_t)cap && n <= (size_t)INT32_MAX) {
                memcpy(out, u, n);
                return (int32_t)n;
            }
            return 0;
        }
    }
    pthread_mutex_lock(&m->lock);
    size_t n = (m->current_uri != NULL) ? strlen(m->current_uri) : 0;
    int32_t r = 0;
    if (n > 0 && n <= (size_t)cap && n <= (size_t)INT32_MAX) {
        memcpy(out, m->current_uri, n);
        r = (int32_t)n;
    }
    pthread_mutex_unlock(&m->lock);
    return r;
}

int32_t vasa_wk_mbox_peek_len(const void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int32_t r = (m->ipc_head != NULL && m->ipc_head->msg != NULL) ? (int32_t)strlen(m->ipc_head->msg) : -1;
    pthread_mutex_unlock(&m->lock);
    return r;
}

uint64_t vasa_wk_mbox_peek_nav_id(const void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return 0;
    }
    pthread_mutex_lock(&m->lock);
    uint64_t r = (m->ipc_head != NULL) ? m->ipc_head->nav_id : 0;
    pthread_mutex_unlock(&m->lock);
    return r;
}

int32_t vasa_wk_mbox_peek_origin_len(const void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int32_t r = (m->ipc_head != NULL && m->ipc_head->origin != NULL) ? (int32_t)strlen(m->ipc_head->origin) : -1;
    pthread_mutex_unlock(&m->lock);
    return r;
}

int32_t vasa_wk_mbox_copy_origin(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    if (m->ipc_head == NULL || m->ipc_head->origin == NULL) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    size_t n = strlen(m->ipc_head->origin);
    if (n > (size_t)cap || n > (size_t)INT32_MAX) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    memcpy(out, m->ipc_head->origin, n);
    pthread_mutex_unlock(&m->lock);
    return (int32_t)n;
}

int32_t vasa_wk_mbox_pop_into(void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    vasa_wk_ipc_node_t *node = m->ipc_head;
    if (node == NULL) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    m->ipc_head = node->next;
    if (m->ipc_head == NULL) {
        m->ipc_tail = NULL;
    }
    pthread_mutex_unlock(&m->lock);

    size_t n = node->msg != NULL ? strlen(node->msg) : 0;
    int32_t r = -1;
    if (n <= (size_t)cap && n <= (size_t)INT32_MAX) {
        if (n > 0) {
            memcpy(out, node->msg, n);
        }
        r = (int32_t)n;
    }
    free(node->msg);
    free(node->origin);
    free(node);
    return r;
}

int32_t vasa_wk_mbox_peek_uri_len(const void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    int32_t r = (m->uri_head != NULL && m->uri_head->uri != NULL) ? (int32_t)strlen(m->uri_head->uri) : -1;
    pthread_mutex_unlock(&m->lock);
    return r;
}

int32_t vasa_wk_mbox_peek_uri_into(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    pthread_mutex_lock(&m->lock);
    if (m->uri_head == NULL || m->uri_head->uri == NULL) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    size_t n = strlen(m->uri_head->uri);
    if (n > (size_t)cap || n > (size_t)INT32_MAX) {
        pthread_mutex_unlock(&m->lock);
        return -1;
    }
    memcpy(out, m->uri_head->uri, n);
    pthread_mutex_unlock(&m->lock);
    return (int32_t)n;
}

void vasa_wk_mbox_reply_uri(
    void *mbox,
    uint16_t status,
    const char *mime,
    const uint8_t *body,
    uint64_t len
) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL) {
            return;
        }
        pthread_mutex_lock(&m->lock);
        vasa_wk_uri_node_t *u = m->uri_head;
        if (u != NULL) {
            m->uri_head = u->next;
            if (m->uri_head == NULL) {
                m->uri_tail = NULL;
            }
        }
        pthread_mutex_unlock(&m->lock);
        if (u == NULL) {
            return;
        }
        id<WKURLSchemeTask> task = (id<WKURLSchemeTask>)CFBridgingRelease(u->task);
        u->task = NULL;
        if (task != nil && !u->stopped) {
            NSString *nsUri = u->uri != NULL ? [NSString stringWithUTF8String:u->uri] : @"vasa://localhost/";
            NSURL *url = (nsUri != nil ? [NSURL URLWithString:nsUri] : nil) ?: [NSURL URLWithString:@"vasa://localhost/"];
            NSString *nsMime = (mime != NULL && mime[0] != '\0')
                ? [NSString stringWithUTF8String:mime]
                : @"application/octet-stream";
            NSData *data = (body != NULL && len > 0)
                ? [NSData dataWithBytes:body length:(NSUInteger)len]
                : [NSData data];
            NSString *lenStr = [NSString stringWithFormat:@"%llu", (unsigned long long)len];
            NSDictionary *headers = @{
                @"Content-Type": nsMime ?: @"application/octet-stream",
                @"Content-Length": lenStr,
                @"X-Content-Type-Options": @"nosniff",
                @"Cache-Control": @"no-store",
                @"Access-Control-Allow-Origin": @"vasa://localhost"
            };
            NSHTTPURLResponse *resp = [[NSHTTPURLResponse alloc] initWithURL:url
                                                                  statusCode:(NSInteger)status
                                                                 HTTPVersion:@"HTTP/1.1"
                                                                headerFields:headers];
            [task didReceiveResponse:resp];
            [task didReceiveData:data];
            [task didFinish];
        }
        free(u->uri);
        free(u);
    }
}

void vasa_wk_mbox_reject_uri(void *mbox, const char *message) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL) {
            return;
        }
        pthread_mutex_lock(&m->lock);
        vasa_wk_uri_node_t *u = m->uri_head;
        if (u != NULL) {
            m->uri_head = u->next;
            if (m->uri_head == NULL) {
                m->uri_tail = NULL;
            }
        }
        pthread_mutex_unlock(&m->lock);
        if (u == NULL) {
            return;
        }
        id<WKURLSchemeTask> task = (id<WKURLSchemeTask>)CFBridgingRelease(u->task);
        u->task = NULL;
        if (task != nil && !u->stopped) {
            NSString *msg = (message != NULL && message[0] != '\0')
                ? [NSString stringWithUTF8String:message]
                : @"vasa URI request rejected";
            NSError *err = [NSError errorWithDomain:@"vasa.wkwebview"
                                               code:NSURLErrorBadURL
                                           userInfo:@{NSLocalizedDescriptionKey: msg ?: @"rejected"}];
            [task didFailWithError:err];
        }
        free(u->uri);
        free(u);
    }
}

void vasa_wk_mbox_eval_js(void *mbox, const char *script, uint64_t len) {
    @autoreleasepool {
        vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
        if (m == NULL || m->webview == NULL || script == NULL || len == 0 || len > (uint64_t)INT32_MAX || vasa_wk_mbox_closed(m)) {
            return;
        }
        size_t actual_len = vasa_wk_bounded_strlen(script, len);
        if (actual_len == 0) {
            return;
        }
        NSString *ns = [[NSString alloc] initWithBytes:script length:(NSUInteger)actual_len encoding:NSUTF8StringEncoding];
        if (ns != nil) {
            [VASA_WK_WV(m) evaluateJavaScript:ns completionHandler:nil];
        }
    }
}

void vasa_wk_mbox_eval_js_for_nav(
    void *mbox,
    uint64_t expected_nav_id,
    const char *script,
    uint64_t len
) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL || vasa_wk_mbox_closed(m)) {
        return;
    }
    if (!atomic_load_explicit(&m->load_committed, memory_order_acquire)) {
        return;
    }
    if (expected_nav_id != 0 && atomic_load_explicit(&m->nav_id, memory_order_acquire) != expected_nav_id) {
        return;
    }
    vasa_wk_mbox_eval_js(mbox, script, len);
}

int32_t vasa_wk_mbox_pump_async(void *mbox) {
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (m == NULL) {
        return 1;
    }
    if (atomic_load_explicit(&m->close_requested, memory_order_acquire)) {
        if (m->handle_id != 0) {
            vasa_wk_handle_close(m->handle_id);
        }
        return 1;
    }
    return 0;
}

void vasa_wk_pump_events(int32_t blocking) {
    @autoreleasepool {
        vasa_wk_ensure_nsapp();
        NSDate *limit = blocking ? [NSDate dateWithTimeIntervalSinceNow:0.05] : [NSDate distantPast];
        NSEvent *ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                         untilDate:limit
                                            inMode:NSDefaultRunLoopMode
                                           dequeue:YES];
        if (ev != nil) {
            [NSApp sendEvent:ev];
            while ((ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate distantPast]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES]) != nil) {
                [NSApp sendEvent:ev];
            }
        }
        [NSApp updateWindows];
    }
}

void *vasa_wk_loop_new(void) {
    @autoreleasepool {
        vasa_wk_ensure_nsapp();
    }
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)calloc(1, sizeof(vasa_wk_loop_t));
    if (lp == NULL) {
        return NULL;
    }
    if (pthread_mutex_init(&lp->lock, NULL) != 0) {
        free(lp);
        return NULL;
    }
    atomic_init(&lp->ref_count, 1);
    lp->next_id = 1;
    return lp;
}

void vasa_wk_loop_free(void *loop) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    if (lp == NULL) {
        return;
    }
    atomic_store_explicit(&lp->freed, 1, memory_order_release);
    pthread_mutex_lock(&lp->lock);
    vasa_wk_loop_slot_t *old_slots = lp->slots;
    size_t old_count = lp->slot_count;
    lp->slots = NULL;
    lp->slot_count = 0;
    lp->slot_cap = 0;
    while (lp->evt_head != NULL) {
        vasa_wk_loop_evt_t *ev = lp->evt_head;
        lp->evt_head = ev->next;
        free(ev);
    }
    lp->evt_tail = NULL;
    pthread_mutex_unlock(&lp->lock);

    for (size_t i = 0; i < old_count; i++) {
        vasa_wk_mbox_t *sm = old_slots[i].mbox;
        if (sm != NULL) {
            sm->loop = NULL;
            sm->loop_window_id = 0;
            vasa_wk_shutdown_widgets(sm);
            vasa_wk_mbox_release_ref(sm);
            vasa_wk_loop_release(lp);
        }
    }
    free(old_slots);
    vasa_wk_loop_release(lp);
}

uint64_t vasa_wk_loop_attach(void *loop, void *mbox) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    vasa_wk_mbox_t *m = (vasa_wk_mbox_t *)mbox;
    if (lp == NULL || m == NULL || atomic_load_explicit(&lp->freed, memory_order_acquire)
        || vasa_wk_mbox_closed(m) || m->loop != NULL) {
        return 0;
    }
    pthread_mutex_lock(&lp->lock);
    if (lp->slot_count == lp->slot_cap) {
        size_t next_cap = lp->slot_cap == 0 ? 8 : lp->slot_cap * 2;
        vasa_wk_loop_slot_t *grown = (vasa_wk_loop_slot_t *)realloc(
            lp->slots, next_cap * sizeof(vasa_wk_loop_slot_t));
        if (grown == NULL) {
            pthread_mutex_unlock(&lp->lock);
            return 0;
        }
        lp->slots = grown;
        lp->slot_cap = next_cap;
    }
    uint64_t wid = lp->next_id++;
    if (lp->next_id == 0) {
        lp->next_id = 1;
    }
    vasa_wk_mbox_retain(m);
    vasa_wk_loop_retain(lp);
    m->loop = lp;
    m->loop_window_id = wid;
    lp->slots[lp->slot_count].id = wid;
    lp->slots[lp->slot_count].mbox = m;
    lp->slot_count++;
    pthread_mutex_unlock(&lp->lock);
    return wid;
}

void *vasa_wk_loop_window_mbox(void *loop, uint64_t window_id) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    if (lp == NULL || window_id == 0 || atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return NULL;
    }
    pthread_mutex_lock(&lp->lock);
    vasa_wk_mbox_t *found = NULL;
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == window_id) {
            found = lp->slots[i].mbox;
            if (found != NULL && atomic_load_explicit(&found->released, memory_order_acquire)) {
                found = NULL;
            }
            break;
        }
    }
    pthread_mutex_unlock(&lp->lock);
    return found;
}

static void vasa_wk_loop_strip_window_evts_locked(vasa_wk_loop_t *lp, uint64_t window_id) {
    vasa_wk_loop_evt_t *prev = NULL;
    vasa_wk_loop_evt_t *cur = lp->evt_head;
    while (cur != NULL) {
        vasa_wk_loop_evt_t *next = cur->next;
        if (cur->payload.window_id == window_id) {
            if (prev != NULL) {
                prev->next = next;
            } else {
                lp->evt_head = next;
            }
            if (lp->evt_tail == cur) {
                lp->evt_tail = prev;
            }
            free(cur);
        } else {
            prev = cur;
        }
        cur = next;
    }
}

int32_t vasa_wk_loop_close_window(void *loop, uint64_t window_id) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    if (lp == NULL || window_id == 0 || atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return 0;
    }
    vasa_wk_mbox_t *m = NULL;
    pthread_mutex_lock(&lp->lock);
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == window_id) {
            m = lp->slots[i].mbox;
            lp->slots[i] = lp->slots[lp->slot_count - 1];
            lp->slot_count--;
            if (m != NULL) {
                m->loop = NULL;
                m->loop_window_id = 0;
            }
            vasa_wk_loop_strip_window_evts_locked(lp, window_id);
            vasa_wk_loop_evt_t *ev = (vasa_wk_loop_evt_t *)calloc(1, sizeof(vasa_wk_loop_evt_t));
            if (ev != NULL) {
                ev->payload.window_id = window_id;
                ev->payload.kind = VASA_EVT_DESTROYED;
                if (lp->evt_tail != NULL) {
                    lp->evt_tail->next = ev;
                } else {
                    lp->evt_head = ev;
                }
                lp->evt_tail = ev;
            }
            break;
        }
    }
    pthread_mutex_unlock(&lp->lock);
    if (m == NULL) {
        return 0;
    }
    vasa_wk_shutdown_widgets(m);
    vasa_wk_mbox_release_ref(m);
    vasa_wk_loop_release(lp);
    vasa_wk_wake_event_loop();
    return 1;
}

int32_t vasa_wk_loop_discard_window(void *loop, uint64_t window_id) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    if (lp == NULL || window_id == 0 || atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return 0;
    }
    vasa_wk_mbox_t *m = NULL;
    pthread_mutex_lock(&lp->lock);
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == window_id) {
            m = lp->slots[i].mbox;
            lp->slots[i] = lp->slots[lp->slot_count - 1];
            lp->slot_count--;
            if (m != NULL) {
                m->loop = NULL;
                m->loop_window_id = 0;
            }
            vasa_wk_loop_strip_window_evts_locked(lp, window_id);
            break;
        }
    }
    pthread_mutex_unlock(&lp->lock);
    if (m == NULL) {
        return 0;
    }
    vasa_wk_mbox_release_ref(m);
    vasa_wk_loop_release(lp);
    return 1;
}

uint64_t vasa_wk_loop_window_count(const void *loop) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    if (lp == NULL) {
        return 0;
    }
    pthread_mutex_lock(&lp->lock);
    uint64_t cnt = 0;
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].mbox != NULL && !vasa_wk_mbox_closed(lp->slots[i].mbox)) {
            cnt++;
        }
    }
    pthread_mutex_unlock(&lp->lock);
    return cnt;
}

int32_t vasa_wk_loop_pump_async(void *loop) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    if (lp == NULL) {
        return 0;
    }
    return 0;
}

int32_t vasa_wk_loop_poll_evt(
    void *loop,
    uint64_t *out_window_id,
    int32_t *out_kind,
    int32_t *out_arg0,
    int32_t *out_arg1
) {
    vasa_wk_loop_t *lp = (vasa_wk_loop_t *)loop;
    if (lp == NULL || out_window_id == NULL || out_kind == NULL || out_arg0 == NULL || out_arg1 == NULL) {
        return 0;
    }
    pthread_mutex_lock(&lp->lock);
    vasa_wk_loop_evt_t *ev = lp->evt_head;
    if (ev != NULL) {
        lp->evt_head = ev->next;
        if (lp->evt_head == NULL) {
            lp->evt_tail = NULL;
        }
    }
    pthread_mutex_unlock(&lp->lock);
    if (ev == NULL) {
        return 0;
    }
    *out_window_id = ev->payload.window_id;
    *out_kind = ev->payload.kind;
    *out_arg0 = ev->payload.arg0;
    *out_arg1 = ev->payload.arg1;
    free(ev);
    return 1;
}
