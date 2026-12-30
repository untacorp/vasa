#include "bridge_win.h"

#include <windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wincrypt.h>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
#ifndef BIF_NEWDIALOGSTYLE
#define BIF_NEWDIALOGSTYLE 0x0040
#endif

#include <ctype.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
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

typedef int64_t EventRegistrationToken;

typedef struct ICoreWebView2Environment ICoreWebView2Environment;
typedef struct ICoreWebView2Controller ICoreWebView2Controller;
typedef struct ICoreWebView2 ICoreWebView2;
typedef struct ICoreWebView2Settings ICoreWebView2Settings;
typedef struct ICoreWebView2WebResourceRequest ICoreWebView2WebResourceRequest;
typedef struct ICoreWebView2WebResourceResponse ICoreWebView2WebResourceResponse;
typedef struct ICoreWebView2WebResourceRequestedEventArgs ICoreWebView2WebResourceRequestedEventArgs;
typedef struct ICoreWebView2Deferral ICoreWebView2Deferral;
typedef struct ICoreWebView2WebMessageReceivedEventArgs ICoreWebView2WebMessageReceivedEventArgs;
typedef struct ICoreWebView2NavigationStartingEventArgs ICoreWebView2NavigationStartingEventArgs;
typedef struct ICoreWebView2NewWindowRequestedEventArgs ICoreWebView2NewWindowRequestedEventArgs;
typedef struct ICoreWebView2SourceChangedEventArgs ICoreWebView2SourceChangedEventArgs;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *This);
    ULONG (STDMETHODCALLTYPE *Release)(void *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *This, HRESULT err, void *res);
} VasaComHandlerVtbl;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *This);
    ULONG (STDMETHODCALLTYPE *Release)(void *This);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *This, void *sender, void *args);
} VasaComEventVtbl;

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2Environment *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2Environment *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2Environment *This);
    HRESULT (STDMETHODCALLTYPE *CreateCoreWebView2Controller)(
        ICoreWebView2Environment *This, HWND parentWindow, void *handler);
    HRESULT (STDMETHODCALLTYPE *CreateWebResourceResponse)(
        ICoreWebView2Environment *This, IStream *content, int statusCode,
        LPCWSTR reasonPhrase, LPCWSTR headers, ICoreWebView2WebResourceResponse **response);
} VasaWV2EnvVtbl;
struct ICoreWebView2Environment { const VasaWV2EnvVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2Controller *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2Controller *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2Controller *This);
    HRESULT (STDMETHODCALLTYPE *get_IsVisible)(ICoreWebView2Controller *This, BOOL *isVisible);
    HRESULT (STDMETHODCALLTYPE *put_IsVisible)(ICoreWebView2Controller *This, BOOL isVisible);
    HRESULT (STDMETHODCALLTYPE *get_Bounds)(ICoreWebView2Controller *This, RECT *bounds);
    HRESULT (STDMETHODCALLTYPE *put_Bounds)(ICoreWebView2Controller *This, RECT bounds);
    void *slot7;
    void *slot8;
    void *slot9;
    void *slot10;
    void *slot11;
    HRESULT (STDMETHODCALLTYPE *MoveFocus)(ICoreWebView2Controller *This, int reason);
    void *slot13;
    void *slot14;
    HRESULT (STDMETHODCALLTYPE *add_GotFocus)(
        ICoreWebView2Controller *This, void *handler, EventRegistrationToken *token);
    void *slot16;
    HRESULT (STDMETHODCALLTYPE *add_LostFocus)(
        ICoreWebView2Controller *This, void *handler, EventRegistrationToken *token);
    void *slot18;
    void *slot19;
    void *slot20;
    void *slot21;
    void *slot22;
    HRESULT (STDMETHODCALLTYPE *NotifyParentWindowPositionChanged)(ICoreWebView2Controller *This);
    HRESULT (STDMETHODCALLTYPE *Close)(ICoreWebView2Controller *This);
    HRESULT (STDMETHODCALLTYPE *get_CoreWebView2)(ICoreWebView2Controller *This, ICoreWebView2 **coreWebView2);
} VasaWV2ControllerVtbl;
struct ICoreWebView2Controller { const VasaWV2ControllerVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2 *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2 *This);
    HRESULT (STDMETHODCALLTYPE *get_Settings)(ICoreWebView2 *This, ICoreWebView2Settings **settings);
    HRESULT (STDMETHODCALLTYPE *get_Source)(ICoreWebView2 *This, LPWSTR *uri);
    HRESULT (STDMETHODCALLTYPE *Navigate)(ICoreWebView2 *This, LPCWSTR uri);
    HRESULT (STDMETHODCALLTYPE *NavigateToString)(ICoreWebView2 *This, LPCWSTR htmlContent);
    HRESULT (STDMETHODCALLTYPE *add_NavigationStarting)(
        ICoreWebView2 *This, void *handler, EventRegistrationToken *token);
    void *slot8;
    void *slot9;
    void *slot10;
    HRESULT (STDMETHODCALLTYPE *add_SourceChanged)(
        ICoreWebView2 *This, void *handler, EventRegistrationToken *token);
    void *slot12;
    void *slot13;
    void *slot14;
    void *slot15;
    void *slot16;
    void *slot17;
    void *slot18;
    void *slot19;
    void *slot20;
    void *slot21;
    void *slot22;
    void *slot23;
    void *slot24;
    void *slot25;
    void *slot26;
    HRESULT (STDMETHODCALLTYPE *AddScriptToExecuteOnDocumentCreated)(
        ICoreWebView2 *This, LPCWSTR javaScript, void *handler);
    HRESULT (STDMETHODCALLTYPE *RemoveScriptToExecuteOnDocumentCreated)(
        ICoreWebView2 *This, LPCWSTR id);
    HRESULT (STDMETHODCALLTYPE *ExecuteScript)(
        ICoreWebView2 *This, LPCWSTR javaScript, void *handler);
    void *slot30;
    void *slot31;
    void *slot32;
    void *slot33;
    HRESULT (STDMETHODCALLTYPE *add_WebMessageReceived)(
        ICoreWebView2 *This, void *handler, EventRegistrationToken *token);
    void *slot35;
    void *slot36;
    void *slot37;
    void *slot38;
    void *slot39;
    void *slot40;
    void *slot41;
    void *slot42;
    void *slot43;
    HRESULT (STDMETHODCALLTYPE *add_NewWindowRequested)(
        ICoreWebView2 *This, void *handler, EventRegistrationToken *token);
    void *slot45;
    void *slot46;
    void *slot47;
    void *slot48;
    void *slot49;
    void *slot50;
    void *slot51;
    void *slot52;
    void *slot53;
    void *slot54;
    HRESULT (STDMETHODCALLTYPE *add_WebResourceRequested)(
        ICoreWebView2 *This, void *handler, EventRegistrationToken *token);
    void *slot56;
    HRESULT (STDMETHODCALLTYPE *AddWebResourceRequestedFilter)(
        ICoreWebView2 *This, LPCWSTR uri, int resourceContext);
} VasaWV2WebViewVtbl;
struct ICoreWebView2 { const VasaWV2WebViewVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2Settings *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2Settings *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2Settings *This);
    HRESULT (STDMETHODCALLTYPE *get_IsScriptEnabled)(ICoreWebView2Settings *This, BOOL *v);
    HRESULT (STDMETHODCALLTYPE *put_IsScriptEnabled)(ICoreWebView2Settings *This, BOOL v);
    HRESULT (STDMETHODCALLTYPE *get_IsWebMessageEnabled)(ICoreWebView2Settings *This, BOOL *v);
    HRESULT (STDMETHODCALLTYPE *put_IsWebMessageEnabled)(ICoreWebView2Settings *This, BOOL v);
    void *slot7;
    void *slot8;
    void *slot9;
    void *slot10;
    HRESULT (STDMETHODCALLTYPE *get_AreDevToolsEnabled)(ICoreWebView2Settings *This, BOOL *v);
    HRESULT (STDMETHODCALLTYPE *put_AreDevToolsEnabled)(ICoreWebView2Settings *This, BOOL v);
} VasaWV2SettingsVtbl;
struct ICoreWebView2Settings { const VasaWV2SettingsVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2WebResourceRequestedEventArgs *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2WebResourceRequestedEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2WebResourceRequestedEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *get_Request)(
        ICoreWebView2WebResourceRequestedEventArgs *This, ICoreWebView2WebResourceRequest **request);
    HRESULT (STDMETHODCALLTYPE *get_Response)(
        ICoreWebView2WebResourceRequestedEventArgs *This, ICoreWebView2WebResourceResponse **response);
    HRESULT (STDMETHODCALLTYPE *put_Response)(
        ICoreWebView2WebResourceRequestedEventArgs *This, ICoreWebView2WebResourceResponse *response);
    HRESULT (STDMETHODCALLTYPE *GetDeferral)(
        ICoreWebView2WebResourceRequestedEventArgs *This, ICoreWebView2Deferral **deferral);
} VasaWV2ResourceArgsVtbl;
struct ICoreWebView2WebResourceRequestedEventArgs { const VasaWV2ResourceArgsVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2WebResourceRequest *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2WebResourceRequest *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2WebResourceRequest *This);
    HRESULT (STDMETHODCALLTYPE *get_Uri)(ICoreWebView2WebResourceRequest *This, LPWSTR *uri);
} VasaWV2ResourceReqVtbl;
struct ICoreWebView2WebResourceRequest { const VasaWV2ResourceReqVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IUnknown *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(IUnknown *This);
    ULONG (STDMETHODCALLTYPE *Release)(IUnknown *This);
} VasaUnknownVtbl;
struct ICoreWebView2WebResourceResponse { const VasaUnknownVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2Deferral *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2Deferral *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2Deferral *This);
    HRESULT (STDMETHODCALLTYPE *Complete)(ICoreWebView2Deferral *This);
} VasaWV2DeferralVtbl;
struct ICoreWebView2Deferral { const VasaWV2DeferralVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2WebMessageReceivedEventArgs *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2WebMessageReceivedEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2WebMessageReceivedEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *get_Source)(ICoreWebView2WebMessageReceivedEventArgs *This, LPWSTR *value);
    HRESULT (STDMETHODCALLTYPE *get_WebMessageAsJson)(ICoreWebView2WebMessageReceivedEventArgs *This, LPWSTR *value);
    HRESULT (STDMETHODCALLTYPE *TryGetWebMessageAsString)(ICoreWebView2WebMessageReceivedEventArgs *This, LPWSTR *value);
} VasaWV2MsgArgsVtbl;
struct ICoreWebView2WebMessageReceivedEventArgs { const VasaWV2MsgArgsVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2NavigationStartingEventArgs *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2NavigationStartingEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2NavigationStartingEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *get_Uri)(ICoreWebView2NavigationStartingEventArgs *This, LPWSTR *uri);
    HRESULT (STDMETHODCALLTYPE *get_IsUserInitiated)(ICoreWebView2NavigationStartingEventArgs *This, BOOL *v);
    HRESULT (STDMETHODCALLTYPE *get_IsRedirected)(ICoreWebView2NavigationStartingEventArgs *This, BOOL *v);
    void *slot6;
    HRESULT (STDMETHODCALLTYPE *get_Cancel)(ICoreWebView2NavigationStartingEventArgs *This, BOOL *cancel);
    HRESULT (STDMETHODCALLTYPE *put_Cancel)(ICoreWebView2NavigationStartingEventArgs *This, BOOL cancel);
    HRESULT (STDMETHODCALLTYPE *get_NavigationId)(ICoreWebView2NavigationStartingEventArgs *This, UINT64 *navId);
} VasaWV2NavArgsVtbl;
struct ICoreWebView2NavigationStartingEventArgs { const VasaWV2NavArgsVtbl *lpVtbl; };

typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(ICoreWebView2NewWindowRequestedEventArgs *This, REFIID riid, void **ppv);
    ULONG (STDMETHODCALLTYPE *AddRef)(ICoreWebView2NewWindowRequestedEventArgs *This);
    ULONG (STDMETHODCALLTYPE *Release)(ICoreWebView2NewWindowRequestedEventArgs *This);
    HRESULT (STDMETHODCALLTYPE *get_Uri)(ICoreWebView2NewWindowRequestedEventArgs *This, LPWSTR *uri);
    HRESULT (STDMETHODCALLTYPE *put_NewWindow)(ICoreWebView2NewWindowRequestedEventArgs *This, ICoreWebView2 *wv);
    HRESULT (STDMETHODCALLTYPE *get_NewWindow)(ICoreWebView2NewWindowRequestedEventArgs *This, ICoreWebView2 **wv);
    HRESULT (STDMETHODCALLTYPE *put_Handled)(ICoreWebView2NewWindowRequestedEventArgs *This, BOOL handled);
} VasaWV2NewWinArgsVtbl;
struct ICoreWebView2NewWindowRequestedEventArgs { const VasaWV2NewWinArgsVtbl *lpVtbl; };

typedef HRESULT (WINAPI *pfn_CreateCoreWebView2EnvironmentWithOptions)(
    LPCWSTR browserExecutableFolder,
    LPCWSTR userDataFolder,
    void *environmentOptions,
    void *environmentCreatedHandler
);

typedef struct vasa_wv2_ipc_node {
    struct vasa_wv2_ipc_node *next;
    char *msg;
    char *origin;
    uint64_t nav_id;
} vasa_wv2_ipc_node_t;

typedef struct vasa_wv2_uri_node {
    struct vasa_wv2_uri_node *next;
    ICoreWebView2WebResourceRequestedEventArgs *args;
    ICoreWebView2Deferral *deferral;
    char *uri;
} vasa_wv2_uri_node_t;

typedef struct vasa_wv2_nav_node {
    struct vasa_wv2_nav_node *next;
    char *uri;
    int32_t kind;
} vasa_wv2_nav_node_t;

typedef struct vasa_wv2_bypass_node {
    struct vasa_wv2_bypass_node *next;
    char *uri;
} vasa_wv2_bypass_node_t;

typedef struct vasa_wv2_loop vasa_wv2_loop_t;

typedef struct vasa_wv2_loop_evt {
    struct vasa_wv2_loop_evt *next;
    uint64_t window_id;
    int32_t kind;
    int32_t arg0;
    int32_t arg1;
} vasa_wv2_loop_evt_t;

typedef struct vasa_wv2_mbox vasa_wv2_mbox_t;

typedef struct {
    const void *lpVtbl;
    atomic_int ref_count;
    vasa_wv2_mbox_t *mbox;
    const GUID *iid;
    uint64_t seq;
} vasa_wv2_com_sink_t;

struct vasa_wv2_mbox {
    vasa_wv2_ipc_node_t *ipc_head;
    vasa_wv2_ipc_node_t *ipc_tail;
    vasa_wv2_uri_node_t *uri_head;
    vasa_wv2_uri_node_t *uri_tail;
    vasa_wv2_nav_node_t *nav_head;
    vasa_wv2_nav_node_t *nav_tail;
    vasa_wv2_bypass_node_t *bypass_head;
    vasa_wv2_bypass_node_t *bypass_tail;

    char **allow_patterns;
    size_t allow_count;
    int32_t restrict_origins;

    CRITICAL_SECTION lock;
    int32_t lock_init;

    HWND hwnd;
    ICoreWebView2Environment *env;
    ICoreWebView2Controller *controller;
    ICoreWebView2 *webview;

    vasa_wv2_com_sink_t *sink_env;
    vasa_wv2_com_sink_t *sink_ctrl;
    vasa_wv2_com_sink_t *sink_msg;
    vasa_wv2_com_sink_t *sink_nav;
    vasa_wv2_com_sink_t *sink_newwin;
    vasa_wv2_com_sink_t *sink_res;
    vasa_wv2_com_sink_t *sink_src;
    vasa_wv2_com_sink_t *sink_got_focus;
    vasa_wv2_com_sink_t *sink_lost_focus;
    vasa_wv2_com_sink_t *sink_script_added;

    vasa_wv2_loop_t *loop;
    uint64_t loop_window_id;
    uint64_t handle_id;

    atomic_int ref_count;
    atomic_int closed;
    atomic_int released;
    atomic_int close_requested;
    atomic_int load_committed;
    atomic_uint_fast64_t nav_id;
    uint64_t desired_script_gen;

    int32_t init_done;
    int32_t init_failed;
    int32_t devtools;
    int32_t visible;
    int32_t resizable;
    int32_t decorations;
    int32_t fullscreen;
    int32_t min_width;
    int32_t min_height;
    int32_t last_width;
    int32_t last_height;
    int32_t last_focused;
    int32_t last_x;
    int32_t last_y;
    int32_t has_last_pos;
    int32_t last_minimized;
    int32_t last_scale_milli;
    int32_t intercept_nav;
    int32_t intercept_close;
    WINDOWPLACEMENT saved_placement;

    LPWSTR init_script_id;
    char *current_uri;
    char ipc_token[65];
};

typedef struct {
    uint64_t id;
    vasa_wv2_mbox_t *mbox;
} vasa_wv2_loop_slot_t;

struct vasa_wv2_loop {
    CRITICAL_SECTION lock;
    vasa_wv2_loop_slot_t *slots;
    size_t slot_count;
    size_t slot_cap;
    vasa_wv2_loop_evt_t *evt_head;
    vasa_wv2_loop_evt_t *evt_tail;
    uint64_t next_id;
    atomic_int ref_count;
    atomic_int freed;
};

static CRITICAL_SECTION g_wv2_handle_lock;
static LONG g_wv2_global_init = 0;
typedef struct {
    uint64_t id;
    vasa_wv2_mbox_t *mbox;
} vasa_wv2_handle_slot_t;
static vasa_wv2_handle_slot_t *g_wv2_handles = NULL;
static size_t g_wv2_handle_count = 0;
static size_t g_wv2_handle_cap = 0;
static uint64_t g_wv2_next_handle_id = 1;
static HMODULE g_wv2_loader_mod = NULL;
static pfn_CreateCoreWebView2EnvironmentWithOptions g_wv2_create_env = NULL;

static const wchar_t *const VASA_WIN_CLASS = L"VasaWebView2WindowClass";
static int g_wv2_class_reg = 0;

static void vasa_wv2_ensure_globals(void) {
    if (InterlockedCompareExchange(&g_wv2_global_init, 1, 0) == 0) {
        InitializeCriticalSection(&g_wv2_handle_lock);
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32 != NULL) {
            typedef BOOL (WINAPI *pfn_dpi)(HANDLE);
            pfn_dpi set_dpi = (pfn_dpi)(void *)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
            if (set_dpi != NULL) {
                set_dpi((HANDLE)(intptr_t)-4);
            }
        }
        InterlockedExchange(&g_wv2_global_init, 2);
    } else {
        while (InterlockedCompareExchange(&g_wv2_global_init, 2, 2) != 2) {
            Sleep(0);
        }
    }
}

static pfn_CreateCoreWebView2EnvironmentWithOptions vasa_wv2_resolve_loader(void) {
    if (g_wv2_create_env != NULL) {
        return g_wv2_create_env;
    }
    wchar_t exe_dir[MAX_PATH];
    DWORD len = GetModuleFileNameW(NULL, exe_dir, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        wchar_t *slash = wcsrchr(exe_dir, L'\\');
        if (slash != NULL && (size_t)(slash - exe_dir) + 20 < MAX_PATH) {
            wcscpy(slash + 1, L"WebView2Loader.dll");
            g_wv2_loader_mod = LoadLibraryW(exe_dir);
        }
    }
    if (g_wv2_loader_mod == NULL) {
        g_wv2_loader_mod = LoadLibraryW(L"WebView2Loader.dll");
    }
    if (g_wv2_loader_mod != NULL) {
        g_wv2_create_env = (pfn_CreateCoreWebView2EnvironmentWithOptions)(void *)GetProcAddress(
            g_wv2_loader_mod, "CreateCoreWebView2EnvironmentWithOptions");
    }
    return g_wv2_create_env;
}

static char *vasa_wv2_strdup(const char *s) {
    if (s == NULL) {
        return NULL;
    }
    size_t n = strlen(s);
    char *copy = (char *)malloc(n + 1);
    if (copy != NULL) {
        memcpy(copy, s, n + 1);
    }
    return copy;
}

static wchar_t *vasa_wv2_utf8_to_wide(const char *s) {
    if (s == NULL) {
        return NULL;
    }
    int need = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (need <= 0) {
        return NULL;
    }
    wchar_t *w = (wchar_t *)malloc((size_t)need * sizeof(wchar_t));
    if (w != NULL) {
        MultiByteToWideChar(CP_UTF8, 0, s, -1, w, need);
    }
    return w;
}

static wchar_t *vasa_wv2_utf8n_to_wide(const char *s, size_t len) {
    if (s == NULL || len == 0) {
        wchar_t *empty = (wchar_t *)calloc(1, sizeof(wchar_t));
        return empty;
    }
    if (len > (size_t)INT_MAX) {
        return NULL;
    }
    int need = MultiByteToWideChar(CP_UTF8, 0, s, (int)len, NULL, 0);
    if (need <= 0) {
        return NULL;
    }
    wchar_t *w = (wchar_t *)malloc(((size_t)need + 1) * sizeof(wchar_t));
    if (w != NULL) {
        MultiByteToWideChar(CP_UTF8, 0, s, (int)len, w, need);
        w[need] = L'\0';
    }
    return w;
}

static char *vasa_wv2_wide_to_utf8(LPCWSTR w) {
    if (w == NULL) {
        return vasa_wv2_strdup("");
    }
    int need = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (need <= 0) {
        return vasa_wv2_strdup("");
    }
    char *s = (char *)malloc((size_t)need);
    if (s != NULL) {
        WideCharToMultiByte(CP_UTF8, 0, w, -1, s, need, NULL, NULL);
    }
    return s;
}

static int vasa_wv2_strncasecmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (tolower(ca) != tolower(cb)) {
            return tolower(ca) - tolower(cb);
        }
        if (ca == '\0') {
            return 0;
        }
    }
    return 0;
}

static char *vasa_wv2_translate_from_internal_uri(const char *utf8) {
    if (utf8 == NULL) {
        return vasa_wv2_strdup("");
    }
    static const char PFX[] = "https://vasa.localhost";
    size_t pfx_len = sizeof(PFX) - 1;
    if (vasa_wv2_strncasecmp(utf8, PFX, pfx_len) == 0 &&
        (utf8[pfx_len] == '\0' || utf8[pfx_len] == '/' || utf8[pfx_len] == '?' || utf8[pfx_len] == '#')) {
        const char *rest = utf8 + pfx_len;
        size_t rest_len = strlen(rest);
        static const char VPFX[] = "vasa://localhost";
        size_t vpfx_len = sizeof(VPFX) - 1;
        char *out = (char *)malloc(vpfx_len + rest_len + 1);
        if (out == NULL) {
            return NULL;
        }
        memcpy(out, VPFX, vpfx_len);
        memcpy(out + vpfx_len, rest, rest_len + 1);
        return out;
    }
    return vasa_wv2_strdup(utf8);
}

static wchar_t *vasa_wv2_translate_to_internal_wide(const char *utf8) {
    if (utf8 == NULL) {
        return NULL;
    }
    static const char VPFX[] = "vasa://localhost";
    size_t vpfx_len = sizeof(VPFX) - 1;
    if (vasa_wv2_strncasecmp(utf8, VPFX, vpfx_len) == 0 &&
        (utf8[vpfx_len] == '\0' || utf8[vpfx_len] == '/' || utf8[vpfx_len] == '?' || utf8[vpfx_len] == '#')) {
        const char *rest = utf8 + vpfx_len;
        size_t rest_len = strlen(rest);
        static const char PFX[] = "https://vasa.localhost";
        size_t pfx_len = sizeof(PFX) - 1;
        char *mapped = (char *)malloc(pfx_len + rest_len + 1);
        if (mapped == NULL) {
            return NULL;
        }
        memcpy(mapped, PFX, pfx_len);
        memcpy(mapped + pfx_len, rest, rest_len + 1);
        wchar_t *w = vasa_wv2_utf8_to_wide(mapped);
        free(mapped);
        return w;
    }
    return vasa_wv2_utf8_to_wide(utf8);
}

static int vasa_wv2_fill_random_hex(char out[65]) {
    static const char HEX[] = "0123456789abcdef";
    HCRYPTPROV prov = 0;
    if (!CryptAcquireContextW(&prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        return 0;
    }
    uint8_t raw[32];
    BOOL ok = CryptGenRandom(prov, sizeof(raw), raw);
    CryptReleaseContext(prov, 0);
    if (!ok) {
        return 0;
    }
    for (size_t i = 0; i < sizeof(raw); i++) {
        out[i * 2] = HEX[(raw[i] >> 4) & 0x0F];
        out[i * 2 + 1] = HEX[raw[i] & 0x0F];
    }
    out[64] = '\0';
    return 1;
}

static size_t vasa_wv2_bounded_strlen(const char *s, uint64_t cap) {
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

static char *vasa_wv2_extract_origin_copy(const char *raw) {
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

static int vasa_wv2_strcasecmp(const char *a, const char *b) {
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

static int vasa_wv2_origin_allowed_locked(const vasa_wv2_mbox_t *m, const char *uri) {
    if (!m->restrict_origins) {
        return 1;
    }
    char *norm = vasa_wv2_extract_origin_copy(uri);
    if (norm == NULL) {
        return 0;
    }
    int matched = 0;
    for (size_t i = 0; i < m->allow_count; i++) {
        const char *pat = m->allow_patterns[i];
        if (pat == NULL) {
            continue;
        }
        char *pat_orig = vasa_wv2_extract_origin_copy(pat);
        if (pat_orig != NULL) {
            if (vasa_wv2_strcasecmp(pat_orig, norm) == 0) {
                matched = 1;
            }
            free(pat_orig);
        } else if (vasa_wv2_strcasecmp(pat, norm) == 0) {
            matched = 1;
        }
        if (matched) {
            break;
        }
    }
    free(norm);
    return matched;
}

static void vasa_wv2_clear_allow_patterns_locked(vasa_wv2_mbox_t *m) {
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

static int vasa_wv2_is_safe_external_utf8(const char *uri) {
    if (uri == NULL || uri[0] == '\0') {
        return 0;
    }
    for (const char *p = uri; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c <= ' ' || c >= 0x7f) {
            return 0;
        }
    }
    if (vasa_wv2_strncasecmp(uri, "http://", 7) == 0 || vasa_wv2_strncasecmp(uri, "https://", 8) == 0) {
        const char *sep = strstr(uri, "://");
        if (sep == NULL) {
            return 0;
        }
        const char *auth = sep + 3;
        if (auth[0] == '\0' || auth[0] == '/') {
            return 0;
        }
        const char *slash = strchr(auth, '/');
        const char *at = strchr(auth, '@');
        if (at != NULL && (slash == NULL || at < slash)) {
            return 0;
        }
        return 1;
    }
    if (vasa_wv2_strncasecmp(uri, "mailto:", 7) == 0) {
        const char *rest = uri + 7;
        if (rest[0] == '\0' || rest[0] == '/' || rest[0] == '?') {
            return 0;
        }
        const char *q = strchr(rest, '?');
        const char *at = strchr(rest, '@');
        if (at == NULL || at == rest || (q != NULL && at >= q) || at[1] == '\0') {
            return 0;
        }
        return 1;
    }
    return 0;
}

static void vasa_wv2_loop_retain(vasa_wv2_loop_t *lp) {
    if (lp != NULL) {
        atomic_fetch_add_explicit(&lp->ref_count, 1, memory_order_relaxed);
    }
}

static void vasa_wv2_loop_release(vasa_wv2_loop_t *lp) {
    if (lp != NULL && atomic_fetch_sub_explicit(&lp->ref_count, 1, memory_order_acq_rel) == 1) {
        DeleteCriticalSection(&lp->lock);
        free(lp);
    }
}

static void vasa_wv2_loop_push_evt(vasa_wv2_mbox_t *m, int32_t kind, int32_t arg0, int32_t arg1) {
    if (m == NULL || m->loop == NULL || m->loop_window_id == 0) {
        return;
    }
    vasa_wv2_loop_t *lp = m->loop;
    if (atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return;
    }
    vasa_wv2_loop_evt_t *ev = (vasa_wv2_loop_evt_t *)calloc(1, sizeof(vasa_wv2_loop_evt_t));
    if (ev == NULL) {
        return;
    }
    ev->window_id = m->loop_window_id;
    ev->kind = kind;
    ev->arg0 = arg0;
    ev->arg1 = arg1;

    EnterCriticalSection(&lp->lock);
    if (lp->evt_tail != NULL) {
        lp->evt_tail->next = ev;
    } else {
        lp->evt_head = ev;
    }
    lp->evt_tail = ev;
    LeaveCriticalSection(&lp->lock);
}

static void vasa_wv2_mbox_cleanup_queues(vasa_wv2_mbox_t *m) {
    EnterCriticalSection(&m->lock);
    while (m->ipc_head != NULL) {
        vasa_wv2_ipc_node_t *n = m->ipc_head;
        m->ipc_head = n->next;
        free(n->msg);
        free(n->origin);
        free(n);
    }
    m->ipc_tail = NULL;

    while (m->uri_head != NULL) {
        vasa_wv2_uri_node_t *u = m->uri_head;
        m->uri_head = u->next;
        if (u->deferral != NULL) {
            u->deferral->lpVtbl->Complete(u->deferral);
            u->deferral->lpVtbl->Release(u->deferral);
        }
        if (u->args != NULL) {
            u->args->lpVtbl->Release(u->args);
        }
        free(u->uri);
        free(u);
    }
    m->uri_tail = NULL;

    while (m->nav_head != NULL) {
        vasa_wv2_nav_node_t *nv = m->nav_head;
        m->nav_head = nv->next;
        free(nv->uri);
        free(nv);
    }
    m->nav_tail = NULL;

    while (m->bypass_head != NULL) {
        vasa_wv2_bypass_node_t *bp = m->bypass_head;
        m->bypass_head = bp->next;
        free(bp->uri);
        free(bp);
    }
    m->bypass_tail = NULL;

    vasa_wv2_clear_allow_patterns_locked(m);
    free(m->current_uri);
    m->current_uri = NULL;
    if (m->init_script_id != NULL) {
        CoTaskMemFree(m->init_script_id);
        m->init_script_id = NULL;
    }
    LeaveCriticalSection(&m->lock);
}

static void vasa_wv2_release_sink(vasa_wv2_com_sink_t **slot) {
    if (*slot != NULL) {
        (*slot)->mbox = NULL;
        const VasaUnknownVtbl *vt = (const VasaUnknownVtbl *)(*slot)->lpVtbl;
        vt->Release((IUnknown *)*slot);
        *slot = NULL;
    }
}

static void vasa_wv2_mbox_destroy(vasa_wv2_mbox_t *m) {
    if (m == NULL) {
        return;
    }
    vasa_wv2_mbox_cleanup_queues(m);
    if (m->webview != NULL) {
        m->webview->lpVtbl->Release(m->webview);
        m->webview = NULL;
    }
    if (m->controller != NULL) {
        m->controller->lpVtbl->Release(m->controller);
        m->controller = NULL;
    }
    if (m->env != NULL) {
        m->env->lpVtbl->Release(m->env);
        m->env = NULL;
    }
    vasa_wv2_release_sink(&m->sink_env);
    vasa_wv2_release_sink(&m->sink_ctrl);
    vasa_wv2_release_sink(&m->sink_msg);
    vasa_wv2_release_sink(&m->sink_nav);
    vasa_wv2_release_sink(&m->sink_newwin);
    vasa_wv2_release_sink(&m->sink_res);
    vasa_wv2_release_sink(&m->sink_src);
    vasa_wv2_release_sink(&m->sink_got_focus);
    vasa_wv2_release_sink(&m->sink_lost_focus);
    vasa_wv2_release_sink(&m->sink_script_added);
    if (m->lock_init) {
        DeleteCriticalSection(&m->lock);
    }
    free(m);
}

void vasa_wv2_mbox_retain(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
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

void vasa_wv2_mbox_release_ref(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    int prev = atomic_fetch_sub_explicit(&m->ref_count, 1, memory_order_acq_rel);
    if (prev == 1) {
        vasa_wv2_mbox_destroy(m);
    }
}

static const GUID VASA_IID_IUNKNOWN = {
    0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}
};
static const GUID VASA_IID_ENV_COMPLETED = {
    0x4e8a3389, 0xc9d8, 0x4bd2, {0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d}
};
static const GUID VASA_IID_CTRL_COMPLETED = {
    0x6c4819f3, 0xc9b7, 0x4260, {0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c}
};
static const GUID VASA_IID_NAV_STARTING = {
    0x9adbe429, 0xf36d, 0x432b, {0x9d, 0xdc, 0xf8, 0x88, 0x1f, 0xbd, 0x76, 0xe3}
};
static const GUID VASA_IID_NEW_WINDOW = {
    0xd4c185fe, 0xc81c, 0x4989, {0x97, 0xaf, 0x2d, 0x3f, 0xa7, 0xab, 0x56, 0x51}
};
static const GUID VASA_IID_WEB_RESOURCE = {
    0xab00b74c, 0x15f1, 0x4646, {0x80, 0xe8, 0xe7, 0x63, 0x41, 0xd2, 0x5d, 0x71}
};
static const GUID VASA_IID_WEB_MESSAGE = {
    0x57213f19, 0x00e6, 0x49fa, {0x8e, 0x07, 0x89, 0x8e, 0xa0, 0x1e, 0xcb, 0xd2}
};
static const GUID VASA_IID_SOURCE_CHANGED = {
    0x3c067f9f, 0x5388, 0x4772, {0x8b, 0x48, 0x79, 0xf7, 0xef, 0x1a, 0xb3, 0x7c}
};
static const GUID VASA_IID_FOCUS_CHANGED = {
    0x05ea24bd, 0x6452, 0x4926, {0x90, 0x14, 0x4b, 0x82, 0xb4, 0x98, 0x13, 0x5d}
};
static const GUID VASA_IID_SCRIPT_ADDED = {
    0xb99369f3, 0x9b11, 0x47b5, {0xbc, 0x6f, 0x8e, 0x78, 0x95, 0xfc, 0xea, 0x17}
};

static int vasa_wv2_guid_eq(REFIID a, const GUID *b) {
    return a != NULL && b != NULL && memcmp(a, b, sizeof(GUID)) == 0;
}

static HRESULT STDMETHODCALLTYPE vasa_sink_qi(void *This, REFIID riid, void **ppv) {
    if (ppv == NULL) {
        return E_POINTER;
    }
    vasa_wv2_com_sink_t *s = (vasa_wv2_com_sink_t *)This;
    if (vasa_wv2_guid_eq(riid, &VASA_IID_IUNKNOWN) ||
        (s->iid != NULL && vasa_wv2_guid_eq(riid, s->iid))) {
        *ppv = This;
        ((IUnknown *)This)->lpVtbl->AddRef((IUnknown *)This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE vasa_sink_addref(void *This) {
    vasa_wv2_com_sink_t *s = (vasa_wv2_com_sink_t *)This;
    return (ULONG)(atomic_fetch_add_explicit(&s->ref_count, 1, memory_order_relaxed) + 1);
}

static ULONG STDMETHODCALLTYPE vasa_sink_release(void *This) {
    vasa_wv2_com_sink_t *s = (vasa_wv2_com_sink_t *)This;
    int prev = atomic_fetch_sub_explicit(&s->ref_count, 1, memory_order_acq_rel);
    if (prev == 1) {
        free(s);
        return 0;
    }
    return (ULONG)(prev - 1);
}

static HRESULT STDMETHODCALLTYPE vasa_on_msg_received(void *This, void *sender, void *raw_args) {
    (void)sender;
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL || raw_args == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return S_OK;
    }
    ICoreWebView2WebMessageReceivedEventArgs *args = (ICoreWebView2WebMessageReceivedEventArgs *)raw_args;
    LPWSTR wmsg = NULL;
    if (FAILED(args->lpVtbl->TryGetWebMessageAsString(args, &wmsg)) || wmsg == NULL) {
        return S_OK;
    }
    char *raw = vasa_wv2_wide_to_utf8(wmsg);
    CoTaskMemFree(wmsg);
    if (raw == NULL) {
        return S_OK;
    }
    size_t tok_len = strlen(m->ipc_token);
    size_t raw_len = strlen(raw);
    if (tok_len == 0 || raw_len <= tok_len || strncmp(raw, m->ipc_token, tok_len) != 0 || raw[tok_len] != ':') {
        free(raw);
        return S_OK;
    }
    LPWSTR wsrc = NULL;
    char *src_utf8 = NULL;
    if (SUCCEEDED(args->lpVtbl->get_Source(args, &wsrc)) && wsrc != NULL) {
        char *tmp = vasa_wv2_wide_to_utf8(wsrc);
        CoTaskMemFree(wsrc);
        src_utf8 = vasa_wv2_translate_from_internal_uri(tmp);
        free(tmp);
    } else {
        src_utf8 = vasa_wv2_strdup("");
    }
    char *msg_copy = vasa_wv2_strdup(raw + tok_len + 1);
    free(raw);
    if (msg_copy == NULL || src_utf8 == NULL) {
        free(msg_copy);
        free(src_utf8);
        return S_OK;
    }
    vasa_wv2_ipc_node_t *node = (vasa_wv2_ipc_node_t *)calloc(1, sizeof(vasa_wv2_ipc_node_t));
    if (node == NULL) {
        free(msg_copy);
        free(src_utf8);
        return S_OK;
    }
    node->msg = msg_copy;
    node->origin = src_utf8;
    node->nav_id = atomic_load_explicit(&m->nav_id, memory_order_acquire);

    EnterCriticalSection(&m->lock);
    if (!vasa_wv2_origin_allowed_locked(m, src_utf8)) {
        LeaveCriticalSection(&m->lock);
        free(msg_copy);
        free(src_utf8);
        free(node);
        return S_OK;
    }
    if (m->ipc_tail != NULL) {
        m->ipc_tail->next = node;
    } else {
        m->ipc_head = node;
    }
    m->ipc_tail = node;
    LeaveCriticalSection(&m->lock);

    vasa_wv2_loop_push_evt(m, VASA_EVT_IPC, 0, 0);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE vasa_on_nav_starting(void *This, void *sender, void *raw_args) {
    (void)sender;
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL || raw_args == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return S_OK;
    }
    ICoreWebView2NavigationStartingEventArgs *args = (ICoreWebView2NavigationStartingEventArgs *)raw_args;
    LPWSTR wuri = NULL;
    if (FAILED(args->lpVtbl->get_Uri(args, &wuri)) || wuri == NULL) {
        return S_OK;
    }
    char *raw = vasa_wv2_wide_to_utf8(wuri);
    CoTaskMemFree(wuri);
    char *ext_uri = vasa_wv2_translate_from_internal_uri(raw);
    free(raw);
    if (ext_uri == NULL) {
        return S_OK;
    }

    int bypassed = 0;
    EnterCriticalSection(&m->lock);
    if (m->bypass_head != NULL && m->bypass_head->uri != NULL && strcmp(m->bypass_head->uri, ext_uri) == 0) {
        vasa_wv2_bypass_node_t *bp = m->bypass_head;
        m->bypass_head = bp->next;
        if (m->bypass_head == NULL) {
            m->bypass_tail = NULL;
        }
        free(bp->uri);
        free(bp);
        bypassed = 1;
    }
    LeaveCriticalSection(&m->lock);

    if (bypassed || !m->intercept_nav) {
        atomic_store_explicit(&m->load_committed, 0, memory_order_release);
        atomic_fetch_add_explicit(&m->nav_id, 1, memory_order_acq_rel);
        free(ext_uri);
        return S_OK;
    }

    args->lpVtbl->put_Cancel(args, TRUE);
    vasa_wv2_nav_node_t *node = (vasa_wv2_nav_node_t *)calloc(1, sizeof(vasa_wv2_nav_node_t));
    if (node == NULL) {
        free(ext_uri);
        return S_OK;
    }
    node->uri = ext_uri;
    node->kind = 0;

    EnterCriticalSection(&m->lock);
    if (m->nav_tail != NULL) {
        m->nav_tail->next = node;
    } else {
        m->nav_head = node;
    }
    m->nav_tail = node;
    LeaveCriticalSection(&m->lock);

    vasa_wv2_loop_push_evt(m, VASA_EVT_NAV_REQUEST, 0, 0);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE vasa_on_new_window(void *This, void *sender, void *raw_args) {
    (void)sender;
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL || raw_args == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return S_OK;
    }
    ICoreWebView2NewWindowRequestedEventArgs *args = (ICoreWebView2NewWindowRequestedEventArgs *)raw_args;
    LPWSTR wuri = NULL;
    if (FAILED(args->lpVtbl->get_Uri(args, &wuri)) || wuri == NULL) {
        return S_OK;
    }
    char *raw = vasa_wv2_wide_to_utf8(wuri);
    CoTaskMemFree(wuri);
    char *ext_uri = vasa_wv2_translate_from_internal_uri(raw);
    free(raw);
    if (ext_uri == NULL) {
        return S_OK;
    }
    args->lpVtbl->put_Handled(args, TRUE);
    if (!m->intercept_nav) {
        wchar_t *wtarget = vasa_wv2_translate_to_internal_wide(ext_uri);
        if (wtarget != NULL && m->webview != NULL) {
            m->webview->lpVtbl->Navigate(m->webview, wtarget);
            free(wtarget);
        }
        free(ext_uri);
        return S_OK;
    }

    vasa_wv2_nav_node_t *node = (vasa_wv2_nav_node_t *)calloc(1, sizeof(vasa_wv2_nav_node_t));
    if (node == NULL) {
        free(ext_uri);
        return S_OK;
    }
    node->uri = ext_uri;
    node->kind = 1;

    EnterCriticalSection(&m->lock);
    if (m->nav_tail != NULL) {
        m->nav_tail->next = node;
    } else {
        m->nav_head = node;
    }
    m->nav_tail = node;
    LeaveCriticalSection(&m->lock);

    vasa_wv2_loop_push_evt(m, VASA_EVT_NAV_REQUEST, 1, 0);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE vasa_on_resource_requested(void *This, void *sender, void *raw_args) {
    (void)sender;
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL || raw_args == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return S_OK;
    }
    ICoreWebView2WebResourceRequestedEventArgs *args = (ICoreWebView2WebResourceRequestedEventArgs *)raw_args;
    ICoreWebView2WebResourceRequest *req = NULL;
    if (FAILED(args->lpVtbl->get_Request(args, &req)) || req == NULL) {
        return S_OK;
    }
    LPWSTR wuri = NULL;
    HRESULT hr_uri = req->lpVtbl->get_Uri(req, &wuri);
    req->lpVtbl->Release(req);
    if (FAILED(hr_uri) || wuri == NULL) {
        return S_OK;
    }
    char *raw = vasa_wv2_wide_to_utf8(wuri);
    CoTaskMemFree(wuri);
    char *ext_uri = vasa_wv2_translate_from_internal_uri(raw);
    free(raw);
    if (ext_uri == NULL) {
        return S_OK;
    }

    ICoreWebView2Deferral *def = NULL;
    if (FAILED(args->lpVtbl->GetDeferral(args, &def)) || def == NULL) {
        free(ext_uri);
        return S_OK;
    }
    vasa_wv2_uri_node_t *node = (vasa_wv2_uri_node_t *)calloc(1, sizeof(vasa_wv2_uri_node_t));
    if (node == NULL) {
        def->lpVtbl->Complete(def);
        def->lpVtbl->Release(def);
        free(ext_uri);
        return S_OK;
    }
    args->lpVtbl->AddRef(args);
    node->args = args;
    node->deferral = def;
    node->uri = ext_uri;

    EnterCriticalSection(&m->lock);
    if (m->uri_tail != NULL) {
        m->uri_tail->next = node;
    } else {
        m->uri_head = node;
    }
    m->uri_tail = node;
    LeaveCriticalSection(&m->lock);

    vasa_wv2_loop_push_evt(m, VASA_EVT_URI_REQUEST, 0, 0);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE vasa_on_source_changed(void *This, void *sender, void *raw_args) {
    (void)sender;
    (void)raw_args;
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL || m->webview == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        return S_OK;
    }
    atomic_fetch_add_explicit(&m->nav_id, 1, memory_order_acq_rel);
    atomic_store_explicit(&m->load_committed, 1, memory_order_release);
    LPWSTR wsrc = NULL;
    if (SUCCEEDED(m->webview->lpVtbl->get_Source(m->webview, &wsrc)) && wsrc != NULL) {
        char *raw = vasa_wv2_wide_to_utf8(wsrc);
        CoTaskMemFree(wsrc);
        char *ext = vasa_wv2_translate_from_internal_uri(raw);
        free(raw);
        EnterCriticalSection(&m->lock);
        free(m->current_uri);
        m->current_uri = ext;
        LeaveCriticalSection(&m->lock);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE vasa_on_got_focus(void *This, void *sender, void *args) {
    (void)sender;
    (void)args;
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m != NULL && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
        if (m->last_focused != 1) {
            m->last_focused = 1;
            vasa_wv2_loop_push_evt(m, VASA_EVT_FOCUSED, 1, 0);
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE vasa_on_lost_focus(void *This, void *sender, void *args) {
    (void)sender;
    (void)args;
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m != NULL && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
        if (m->last_focused != 0) {
            m->last_focused = 0;
            vasa_wv2_loop_push_evt(m, VASA_EVT_FOCUSED, 0, 0);
        }
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE vasa_on_script_added(void *This, HRESULT err, void *res) {
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL || FAILED(err) || res == NULL) {
        return S_OK;
    }
    LPCWSTR sid = (LPCWSTR)res;
    if (atomic_load_explicit(&m->closed, memory_order_acquire) || m->webview == NULL) {
        return S_OK;
    }
    EnterCriticalSection(&m->lock);
    if (sink->seq != m->desired_script_gen) {
        LeaveCriticalSection(&m->lock);
        m->webview->lpVtbl->RemoveScriptToExecuteOnDocumentCreated(m->webview, sid);
        return S_OK;
    }
    size_t n = wcslen(sid);
    LPWSTR copy = (LPWSTR)CoTaskMemAlloc((n + 1) * sizeof(wchar_t));
    if (copy != NULL) {
        memcpy(copy, sid, (n + 1) * sizeof(wchar_t));
        if (m->init_script_id != NULL) {
            CoTaskMemFree(m->init_script_id);
        }
        m->init_script_id = copy;
    }
    LeaveCriticalSection(&m->lock);
    return S_OK;
}

static const VasaComEventVtbl g_vtbl_msg = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_msg_received };
static const VasaComEventVtbl g_vtbl_nav = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_nav_starting };
static const VasaComEventVtbl g_vtbl_newwin = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_new_window };
static const VasaComEventVtbl g_vtbl_res = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_resource_requested };
static const VasaComEventVtbl g_vtbl_src = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_source_changed };
static const VasaComEventVtbl g_vtbl_got_focus = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_got_focus };
static const VasaComEventVtbl g_vtbl_lost_focus = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_lost_focus };
static const VasaComHandlerVtbl g_vtbl_script_added = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_script_added };

static vasa_wv2_com_sink_t *vasa_wv2_alloc_sink(
    const void *vtbl,
    vasa_wv2_mbox_t *m,
    const GUID *iid,
    uint64_t seq
) {
    vasa_wv2_com_sink_t *s = (vasa_wv2_com_sink_t *)calloc(1, sizeof(vasa_wv2_com_sink_t));
    if (s != NULL) {
        s->lpVtbl = vtbl;
        atomic_init(&s->ref_count, 1);
        s->mbox = m;
        s->iid = iid;
        s->seq = seq;
    }
    return s;
}

static HRESULT STDMETHODCALLTYPE vasa_on_ctrl_created(void *This, HRESULT err, void *res) {
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL) {
        return S_OK;
    }
    if (FAILED(err) || res == NULL) {
        m->init_failed = 1;
        m->init_done = 1;
        return S_OK;
    }
    ICoreWebView2Controller *ctrl = (ICoreWebView2Controller *)res;
    ctrl->lpVtbl->AddRef(ctrl);
    m->controller = ctrl;

    RECT rc;
    GetClientRect(m->hwnd, &rc);
    ctrl->lpVtbl->put_Bounds(ctrl, rc);
    ctrl->lpVtbl->put_IsVisible(ctrl, m->visible ? TRUE : FALSE);

    ICoreWebView2 *wv = NULL;
    if (FAILED(ctrl->lpVtbl->get_CoreWebView2(ctrl, &wv)) || wv == NULL) {
        m->init_failed = 1;
        m->init_done = 1;
        return S_OK;
    }
    m->webview = wv;

    ICoreWebView2Settings *settings = NULL;
    if (SUCCEEDED(wv->lpVtbl->get_Settings(wv, &settings)) && settings != NULL) {
        settings->lpVtbl->put_IsScriptEnabled(settings, TRUE);
        settings->lpVtbl->put_IsWebMessageEnabled(settings, TRUE);
        settings->lpVtbl->put_AreDevToolsEnabled(settings, m->devtools ? TRUE : FALSE);
        settings->lpVtbl->Release(settings);
    }

    EventRegistrationToken tok = 0;
    m->sink_msg = vasa_wv2_alloc_sink(&g_vtbl_msg, m, &VASA_IID_WEB_MESSAGE, 0);
    m->sink_nav = vasa_wv2_alloc_sink(&g_vtbl_nav, m, &VASA_IID_NAV_STARTING, 0);
    m->sink_newwin = vasa_wv2_alloc_sink(&g_vtbl_newwin, m, &VASA_IID_NEW_WINDOW, 0);
    m->sink_res = vasa_wv2_alloc_sink(&g_vtbl_res, m, &VASA_IID_WEB_RESOURCE, 0);
    m->sink_src = vasa_wv2_alloc_sink(&g_vtbl_src, m, &VASA_IID_SOURCE_CHANGED, 0);
    m->sink_got_focus = vasa_wv2_alloc_sink(&g_vtbl_got_focus, m, &VASA_IID_FOCUS_CHANGED, 0);
    m->sink_lost_focus = vasa_wv2_alloc_sink(&g_vtbl_lost_focus, m, &VASA_IID_FOCUS_CHANGED, 0);

    if (m->sink_msg == NULL || m->sink_nav == NULL || m->sink_newwin == NULL ||
        m->sink_res == NULL || m->sink_src == NULL) {
        m->init_failed = 1;
        m->init_done = 1;
        return S_OK;
    }

    if (FAILED(wv->lpVtbl->add_WebMessageReceived(wv, m->sink_msg, &tok)) ||
        FAILED(wv->lpVtbl->add_NavigationStarting(wv, m->sink_nav, &tok)) ||
        FAILED(wv->lpVtbl->add_NewWindowRequested(wv, m->sink_newwin, &tok)) ||
        FAILED(wv->lpVtbl->add_SourceChanged(wv, m->sink_src, &tok)) ||
        FAILED(wv->lpVtbl->AddWebResourceRequestedFilter(wv, L"https://vasa.localhost/*", 0)) ||
        FAILED(wv->lpVtbl->add_WebResourceRequested(wv, m->sink_res, &tok))) {
        m->init_failed = 1;
        m->init_done = 1;
        return S_OK;
    }
    if (m->sink_got_focus != NULL) {
        ctrl->lpVtbl->add_GotFocus(ctrl, m->sink_got_focus, &tok);
    }
    if (m->sink_lost_focus != NULL) {
        ctrl->lpVtbl->add_LostFocus(ctrl, m->sink_lost_focus, &tok);
    }

    m->init_done = 1;
    return S_OK;
}

static const VasaComHandlerVtbl g_vtbl_ctrl = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_ctrl_created };

static HRESULT STDMETHODCALLTYPE vasa_on_env_created(void *This, HRESULT err, void *res) {
    vasa_wv2_com_sink_t *sink = (vasa_wv2_com_sink_t *)This;
    vasa_wv2_mbox_t *m = sink->mbox;
    if (m == NULL) {
        return S_OK;
    }
    if (FAILED(err) || res == NULL) {
        m->init_failed = 1;
        m->init_done = 1;
        return S_OK;
    }
    ICoreWebView2Environment *env = (ICoreWebView2Environment *)res;
    env->lpVtbl->AddRef(env);
    m->env = env;
    m->sink_ctrl = vasa_wv2_alloc_sink(&g_vtbl_ctrl, m, &VASA_IID_CTRL_COMPLETED, 0);
    if (m->sink_ctrl == NULL || FAILED(env->lpVtbl->CreateCoreWebView2Controller(env, m->hwnd, m->sink_ctrl))) {
        m->init_failed = 1;
        m->init_done = 1;
    }
    return S_OK;
}

static const VasaComHandlerVtbl g_vtbl_env = { vasa_sink_qi, vasa_sink_addref, vasa_sink_release, vasa_on_env_created };

static void vasa_wv2_loop_remove_and_notify_close(vasa_wv2_mbox_t *m);

static LRESULT CALLBACK vasa_wv2_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)(intptr_t)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
            return TRUE;
        }
        case WM_MOVE:
            if (m != NULL && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
                if (m->controller != NULL) {
                    m->controller->lpVtbl->NotifyParentWindowPositionChanged(m->controller);
                }
                if (!IsIconic(hwnd)) {
                    RECT wr;
                    if (GetWindowRect(hwnd, &wr)) {
                        int32_t x = (int32_t)wr.left;
                        int32_t y = (int32_t)wr.top;
                        if (!m->has_last_pos || x != m->last_x || y != m->last_y) {
                            m->has_last_pos = 1;
                            m->last_x = x;
                            m->last_y = y;
                            vasa_wv2_loop_push_evt(m, VASA_EVT_MOVED, x, y);
                        }
                    }
                }
            }
            return 0;
        case WM_SIZE:
            if (m != NULL && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
                int32_t minimized = (wp == SIZE_MINIMIZED) ? 1 : 0;
                if (minimized != m->last_minimized) {
                    m->last_minimized = minimized;
                    vasa_wv2_loop_push_evt(m, VASA_EVT_MINIMIZED, minimized, 0);
                }
                RECT rc;
                GetClientRect(hwnd, &rc);
                if (m->controller != NULL) {
                    m->controller->lpVtbl->put_Bounds(m->controller, rc);
                }
                int32_t w = (int32_t)(rc.right - rc.left);
                int32_t h = (int32_t)(rc.bottom - rc.top);
                if (w > 0 && h > 0 && (w != m->last_width || h != m->last_height)) {
                    m->last_width = w;
                    m->last_height = h;
                    vasa_wv2_loop_push_evt(m, VASA_EVT_RESIZED, w, h);
                }
            }
            return 0;
        case WM_DPICHANGED:
            if (m != NULL && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
                UINT dpi = HIWORD(wp);
                if (dpi > 0) {
                    int32_t milli = (int32_t)(((int64_t)dpi * 1000 + 48) / 96);
                    if (milli > 0 && milli != m->last_scale_milli) {
                        m->last_scale_milli = milli;
                        vasa_wv2_loop_push_evt(m, VASA_EVT_SCALE_CHANGED, milli, 0);
                    }
                }
                const RECT *suggested = (const RECT *)lp;
                if (suggested != NULL) {
                    SetWindowPos(
                        hwnd,
                        NULL,
                        suggested->left,
                        suggested->top,
                        suggested->right - suggested->left,
                        suggested->bottom - suggested->top,
                        SWP_NOZORDER | SWP_NOACTIVATE
                    );
                }
            }
            return 0;
        case WM_SETFOCUS:
            if (m != NULL && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
                if (m->controller != NULL) {
                    m->controller->lpVtbl->MoveFocus(m->controller, 0);
                }
                if (m->last_focused != 1) {
                    m->last_focused = 1;
                    vasa_wv2_loop_push_evt(m, VASA_EVT_FOCUSED, 1, 0);
                }
            }
            return 0;
        case WM_KILLFOCUS:
            if (m != NULL && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
                if (m->last_focused != 0) {
                    m->last_focused = 0;
                    vasa_wv2_loop_push_evt(m, VASA_EVT_FOCUSED, 0, 0);
                }
            }
            return 0;
        case WM_GETMINMAXINFO:
            if (m != NULL && (m->min_width > 0 || m->min_height > 0)) {
                MINMAXINFO *mmi = (MINMAXINFO *)lp;
                RECT adj = {0, 0, m->min_width > 0 ? m->min_width : 0, m->min_height > 0 ? m->min_height : 0};
                DWORD style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
                DWORD ex_style = (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
                AdjustWindowRectEx(&adj, style, FALSE, ex_style);
                if (m->min_width > 0) {
                    mmi->ptMinTrackSize.x = adj.right - adj.left;
                }
                if (m->min_height > 0) {
                    mmi->ptMinTrackSize.y = adj.bottom - adj.top;
                }
                return 0;
            }
            break;
        case WM_CLOSE:
            if (m != NULL && m->intercept_close && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
                vasa_wv2_loop_push_evt(m, VASA_EVT_CLOSE_REQUESTED, 0, 0);
                return 0;
            }
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (m != NULL) {
                int was = atomic_exchange_explicit(&m->closed, 1, memory_order_acq_rel);
                if (!was) {
                    vasa_wv2_loop_remove_and_notify_close(m);
                }
                if (m->controller != NULL) {
                    m->controller->lpVtbl->Close(m->controller);
                }
                m->hwnd = NULL;
            }
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void vasa_wv2_ensure_class(void) {
    if (g_wv2_class_reg) {
        return;
    }
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = vasa_wv2_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = VASA_WIN_CLASS;
    if (RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        g_wv2_class_reg = 1;
    }
}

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
) {
    (void)user_agent;
    if (title == NULL || width <= 0 || height <= 0) {
        return NULL;
    }
    vasa_wv2_ensure_globals();
    pfn_CreateCoreWebView2EnvironmentWithOptions create_env = vasa_wv2_resolve_loader();
    if (create_env == NULL) {
        return NULL;
    }
    vasa_wv2_ensure_class();

    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)calloc(1, sizeof(vasa_wv2_mbox_t));
    if (m == NULL) {
        return NULL;
    }
    if (!vasa_wv2_fill_random_hex(m->ipc_token)) {
        free(m);
        return NULL;
    }
    InitializeCriticalSection(&m->lock);
    m->lock_init = 1;
    atomic_init(&m->ref_count, 1);
    atomic_init(&m->closed, 0);
    atomic_init(&m->released, 0);
    atomic_init(&m->close_requested, 0);
    atomic_init(&m->nav_id, 1);
    m->devtools = devtools ? 1 : 0;
    m->visible = visible ? 1 : 0;
    m->resizable = resizable ? 1 : 0;
    m->decorations = decorations ? 1 : 0;
    m->fullscreen = 0;
    m->min_width = min_width;
    m->min_height = min_height;
    m->last_width = width;
    m->last_height = height;
    m->last_focused = visible ? 1 : 0;

    DWORD style = decorations
        ? (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | (resizable ? (WS_THICKFRAME | WS_MAXIMIZEBOX) : 0))
        : (WS_POPUP | (resizable ? WS_THICKFRAME : 0));
    RECT r = {0, 0, width, height};
    AdjustWindowRectEx(&r, style, FALSE, 0);
    wchar_t *wtitle = vasa_wv2_utf8_to_wide(title);
    HWND hwnd = CreateWindowExW(
        0,
        VASA_WIN_CLASS,
        wtitle != NULL ? wtitle : L"Vasa",
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        r.right - r.left,
        r.bottom - r.top,
        NULL,
        NULL,
        GetModuleHandleW(NULL),
        m
    );
    free(wtitle);
    if (hwnd == NULL) {
        vasa_wv2_mbox_destroy(m);
        return NULL;
    }
    m->hwnd = hwnd;
    typedef UINT (WINAPI *pfn_GetDpiForWindow)(HWND);
    pfn_GetDpiForWindow get_dpi = (pfn_GetDpiForWindow)(void *)GetProcAddress(
        GetModuleHandleW(L"user32.dll"),
        "GetDpiForWindow"
    );
    if (get_dpi != NULL) {
        UINT dpi = get_dpi(hwnd);
        m->last_scale_milli = dpi > 0 ? (int32_t)(((int64_t)dpi * 1000 + 48) / 96) : 1000;
    } else {
        m->last_scale_milli = 1000;
    }

    m->sink_env = vasa_wv2_alloc_sink(&g_vtbl_env, m, &VASA_IID_ENV_COMPLETED, 0);
    if (m->sink_env == NULL || FAILED(create_env(NULL, NULL, NULL, m->sink_env))) {
        DestroyWindow(hwnd);
        vasa_wv2_mbox_destroy(m);
        return NULL;
    }

    ULONGLONG start = GetTickCount64();
    while (!m->init_done && !m->init_failed && !atomic_load_explicit(&m->closed, memory_order_acquire)) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (m->init_done || m->init_failed) {
            break;
        }
        if (GetTickCount64() - start > 15000ULL) {
            m->init_failed = 1;
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 15, QS_ALLINPUT);
    }

    if (m->init_failed || m->webview == NULL || atomic_load_explicit(&m->closed, memory_order_acquire)) {
        if (m->hwnd != NULL) {
            DestroyWindow(m->hwnd);
        }
        vasa_wv2_mbox_destroy(m);
        return NULL;
    }

    if (visible) {
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
    }
    if (fullscreen) {
        vasa_wv2_mbox_set_fullscreen(m, 1);
    }
    return m;
}

static void vasa_wv2_loop_remove_and_notify_close(vasa_wv2_mbox_t *m) {
    vasa_wv2_loop_t *lp = m->loop;
    uint64_t wid = m->loop_window_id;
    if (lp == NULL || wid == 0) {
        return;
    }
    int push_destroyed = 0;
    int release_loop_ref = 0;
    EnterCriticalSection(&lp->lock);
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == wid) {
            vasa_wv2_mbox_t *slot_mbox = lp->slots[i].mbox;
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
                vasa_wv2_mbox_release_ref(slot_mbox);
            }
            break;
        }
    }
    if (push_destroyed) {
        vasa_wv2_loop_evt_t *ev = (vasa_wv2_loop_evt_t *)calloc(1, sizeof(vasa_wv2_loop_evt_t));
        if (ev != NULL) {
            ev->window_id = wid;
            ev->kind = VASA_EVT_DESTROYED;
            if (lp->evt_tail != NULL) {
                lp->evt_tail->next = ev;
            } else {
                lp->evt_head = ev;
            }
            lp->evt_tail = ev;
        }
    }
    LeaveCriticalSection(&lp->lock);
    if (release_loop_ref) {
        vasa_wv2_loop_release(lp);
    }
}

static void vasa_wv2_shutdown_widgets(vasa_wv2_mbox_t *m) {
    if (m == NULL) {
        return;
    }
    atomic_store_explicit(&m->closed, 1, memory_order_release);
    if (m->controller != NULL) {
        m->controller->lpVtbl->Close(m->controller);
    }
    if (m->hwnd != NULL) {
        DestroyWindow(m->hwnd);
        m->hwnd = NULL;
    }
}

static void vasa_wv2_dispose_released(vasa_wv2_mbox_t *m) {
    if (m == NULL) {
        return;
    }
    atomic_store_explicit(&m->closed, 1, memory_order_release);
    vasa_wv2_loop_remove_and_notify_close(m);
    vasa_wv2_shutdown_widgets(m);
    vasa_wv2_mbox_release_ref(m);
}

static void vasa_wv2_handle_unregister_locked(vasa_wv2_mbox_t *m) {
    uint64_t hid = m->handle_id;
    if (hid == 0) {
        return;
    }
    for (size_t i = 0; i < g_wv2_handle_count; i++) {
        if (g_wv2_handles[i].id == hid) {
            g_wv2_handles[i] = g_wv2_handles[g_wv2_handle_count - 1];
            g_wv2_handle_count--;
            break;
        }
    }
    m->handle_id = 0;
}

void vasa_wv2_mbox_free(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    vasa_wv2_ensure_globals();
    EnterCriticalSection(&g_wv2_handle_lock);
    int already_released = atomic_exchange_explicit(&m->released, 1, memory_order_acq_rel);
    if (!already_released) {
        vasa_wv2_handle_unregister_locked(m);
    }
    LeaveCriticalSection(&g_wv2_handle_lock);
    if (!already_released) {
        vasa_wv2_dispose_released(m);
    }
}

uint64_t vasa_wv2_handle_register(void *mbox) {
    vasa_wv2_ensure_globals();
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return 0;
    }
    EnterCriticalSection(&g_wv2_handle_lock);
    if (atomic_load_explicit(&m->closed, memory_order_acquire)
        || atomic_load_explicit(&m->released, memory_order_acquire)) {
        LeaveCriticalSection(&g_wv2_handle_lock);
        return 0;
    }
    if (m->handle_id != 0) {
        uint64_t existing = m->handle_id;
        LeaveCriticalSection(&g_wv2_handle_lock);
        return existing;
    }
    if (g_wv2_handle_count == g_wv2_handle_cap) {
        size_t next_cap = g_wv2_handle_cap == 0 ? 16 : g_wv2_handle_cap * 2;
        vasa_wv2_handle_slot_t *grown = (vasa_wv2_handle_slot_t *)realloc(
            g_wv2_handles, next_cap * sizeof(vasa_wv2_handle_slot_t));
        if (grown == NULL) {
            LeaveCriticalSection(&g_wv2_handle_lock);
            return 0;
        }
        g_wv2_handles = grown;
        g_wv2_handle_cap = next_cap;
    }
    uint64_t hid = g_wv2_next_handle_id++;
    if (hid == 0 || hid == UINT64_MAX) {
        hid = 1;
        g_wv2_next_handle_id = 2;
    } else if (g_wv2_next_handle_id == 0 || g_wv2_next_handle_id == UINT64_MAX) {
        g_wv2_next_handle_id = 1;
    }
    m->handle_id = hid;
    g_wv2_handles[g_wv2_handle_count].id = hid;
    g_wv2_handles[g_wv2_handle_count].mbox = m;
    g_wv2_handle_count++;
    LeaveCriticalSection(&g_wv2_handle_lock);
    return hid;
}

void *vasa_wv2_handle_mbox(uint64_t handle_id) {
    if (handle_id == 0) {
        return NULL;
    }
    vasa_wv2_ensure_globals();
    EnterCriticalSection(&g_wv2_handle_lock);
    vasa_wv2_mbox_t *found = NULL;
    for (size_t i = 0; i < g_wv2_handle_count; i++) {
        if (g_wv2_handles[i].id == handle_id) {
            found = g_wv2_handles[i].mbox;
            if (found != NULL && atomic_load_explicit(&found->released, memory_order_acquire)) {
                found = NULL;
            }
            break;
        }
    }
    LeaveCriticalSection(&g_wv2_handle_lock);
    return found;
}

int32_t vasa_wv2_handle_closed(uint64_t handle_id) {
    return vasa_wv2_mbox_closed(vasa_wv2_handle_mbox(handle_id));
}

void vasa_wv2_handle_close(uint64_t handle_id) {
    if (handle_id == 0) {
        return;
    }
    vasa_wv2_ensure_globals();
    vasa_wv2_mbox_t *m = NULL;
    int should_dispose = 0;
    EnterCriticalSection(&g_wv2_handle_lock);
    for (size_t i = 0; i < g_wv2_handle_count; i++) {
        if (g_wv2_handles[i].id == handle_id) {
            m = g_wv2_handles[i].mbox;
            g_wv2_handles[i] = g_wv2_handles[g_wv2_handle_count - 1];
            g_wv2_handle_count--;
            if (m != NULL) {
                m->handle_id = 0;
                should_dispose = (atomic_exchange_explicit(&m->released, 1, memory_order_acq_rel) == 0);
            }
            break;
        }
    }
    LeaveCriticalSection(&g_wv2_handle_lock);
    if (should_dispose) {
        vasa_wv2_dispose_released(m);
    }
}

void vasa_wv2_mbox_load_html(void *mbox, const char *html) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->webview == NULL || html == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    wchar_t *whtml = vasa_wv2_utf8_to_wide(html);
    if (whtml != NULL) {
        m->webview->lpVtbl->NavigateToString(m->webview, whtml);
        free(whtml);
    }
}

void vasa_wv2_mbox_load_uri(void *mbox, const char *uri) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->webview == NULL || uri == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    wchar_t *wuri = vasa_wv2_translate_to_internal_wide(uri);
    if (wuri != NULL) {
        m->webview->lpVtbl->Navigate(m->webview, wuri);
        free(wuri);
    }
}

void vasa_wv2_mbox_set_intercept_close(void *mbox, int32_t enabled) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m != NULL) {
        m->intercept_close = enabled ? 1 : 0;
    }
}

void vasa_wv2_mbox_set_title(void *mbox, const char *title) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || title == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    wchar_t *wt = vasa_wv2_utf8_to_wide(title);
    if (wt != NULL) {
        SetWindowTextW(m->hwnd, wt);
        free(wt);
    }
}

void vasa_wv2_mbox_set_size(void *mbox, int32_t width, int32_t height) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || width <= 0 || height <= 0 || vasa_wv2_mbox_closed(m)) {
        return;
    }
    RECT r = {0, 0, width, height};
    DWORD style = (DWORD)GetWindowLongPtrW(m->hwnd, GWL_STYLE);
    DWORD ex_style = (DWORD)GetWindowLongPtrW(m->hwnd, GWL_EXSTYLE);
    AdjustWindowRectEx(&r, style, FALSE, ex_style);
    SetWindowPos(m->hwnd, NULL, 0, 0, r.right - r.left, r.bottom - r.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void vasa_wv2_mbox_set_min_size(void *mbox, int32_t min_width, int32_t min_height) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    m->min_width = min_width;
    m->min_height = min_height;
}

static void vasa_wv2_apply_window_style(vasa_wv2_mbox_t *m) {
    if (m->hwnd == NULL || m->fullscreen) {
        return;
    }
    DWORD style = (DWORD)GetWindowLongPtrW(m->hwnd, GWL_STYLE);
    DWORD visible_bit = style & WS_VISIBLE;
    DWORD next_style = m->decorations
        ? (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | (m->resizable ? (WS_THICKFRAME | WS_MAXIMIZEBOX) : 0))
        : (WS_POPUP | (m->resizable ? WS_THICKFRAME : 0));
    SetWindowLongPtrW(m->hwnd, GWL_STYLE, (LONG_PTR)(next_style | visible_bit));
    SetWindowPos(m->hwnd, NULL, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void vasa_wv2_mbox_set_resizable(void *mbox, int32_t resizable) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    m->resizable = resizable ? 1 : 0;
    vasa_wv2_apply_window_style(m);
}

void vasa_wv2_mbox_set_decorations(void *mbox, int32_t decorations) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    m->decorations = decorations ? 1 : 0;
    vasa_wv2_apply_window_style(m);
}

void vasa_wv2_mbox_set_fullscreen(void *mbox, int32_t fullscreen) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    int next = fullscreen ? 1 : 0;
    if (next == m->fullscreen) {
        return;
    }
    m->fullscreen = next;
    if (next) {
        m->saved_placement.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(m->hwnd, &m->saved_placement);
        MONITORINFO mi;
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        GetMonitorInfoW(MonitorFromWindow(m->hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
        DWORD style = (DWORD)GetWindowLongPtrW(m->hwnd, GWL_STYLE);
        SetWindowLongPtrW(m->hwnd, GWL_STYLE, (LONG_PTR)((style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP));
        SetWindowPos(
            m->hwnd,
            HWND_TOP,
            mi.rcMonitor.left,
            mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left,
            mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_NOOWNERZORDER | SWP_FRAMECHANGED
        );
    } else {
        vasa_wv2_apply_window_style(m);
        SetWindowPlacement(m->hwnd, &m->saved_placement);
        SetWindowPos(m->hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

void vasa_wv2_mbox_set_visible(void *mbox, int32_t visible) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    m->visible = visible ? 1 : 0;
    ShowWindow(m->hwnd, visible ? SW_SHOW : SW_HIDE);
    if (m->controller != NULL) {
        m->controller->lpVtbl->put_IsVisible(m->controller, visible ? TRUE : FALSE);
    }
}

void vasa_wv2_mbox_set_position(void *mbox, int32_t x, int32_t y) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    SetWindowPos(m->hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void vasa_wv2_mbox_center(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    HMONITOR mon = MonitorFromWindow(m->hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    RECT wr;
    if (mon != NULL && GetMonitorInfoW(mon, &mi) && GetWindowRect(m->hwnd, &wr)) {
        int32_t w = (int32_t)(wr.right - wr.left);
        int32_t h = (int32_t)(wr.bottom - wr.top);
        int32_t mw = (int32_t)(mi.rcWork.right - mi.rcWork.left);
        int32_t mh = (int32_t)(mi.rcWork.bottom - mi.rcWork.top);
        int32_t cx = (int32_t)mi.rcWork.left + (mw > w ? (mw - w) / 2 : 0);
        int32_t cy = (int32_t)mi.rcWork.top + (mh > h ? (mh - h) / 2 : 0);
        SetWindowPos(m->hwnd, NULL, cx, cy, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void vasa_wv2_mbox_minimize(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    ShowWindow(m->hwnd, SW_MINIMIZE);
}

void vasa_wv2_mbox_maximize(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    ShowWindow(m->hwnd, SW_MAXIMIZE);
}

void vasa_wv2_mbox_unmaximize(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    ShowWindow(m->hwnd, SW_RESTORE);
}

void vasa_wv2_mbox_set_always_on_top(void *mbox, int32_t always_on_top) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    SetWindowPos(
        m->hwnd,
        always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
        0,
        0,
        0,
        0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE
    );
}

static int CALLBACK vasa_wv2_browse_cb(HWND hwnd, UINT msg, LPARAM lp, LPARAM data) {
    (void)lp;
    if (msg == BFFM_INITIALIZED && data != 0) {
        SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, data);
    }
    return 0;
}

static int vasa_wv2_append_wide(wchar_t **buf, size_t *len, size_t *cap, const wchar_t *src, size_t n) {
    if (n > (size_t)(SIZE_MAX / sizeof(wchar_t)) - *len - 2) {
        return 0;
    }
    size_t needed = *len + n + 2;
    if (needed > *cap) {
        size_t next = *cap == 0 ? 128 : *cap * 2;
        while (next < needed) {
            if (next > SIZE_MAX / 2) {
                next = needed;
                break;
            }
            next *= 2;
        }
        wchar_t *grown = (wchar_t *)realloc(*buf, next * sizeof(wchar_t));
        if (grown == NULL) {
            return 0;
        }
        *buf = grown;
        *cap = next;
    }
    if (n > 0) {
        memcpy(*buf + *len, src, n * sizeof(wchar_t));
        *len += n;
    }
    return 1;
}

static wchar_t *vasa_wv2_build_filter_str(const char *filters_spec) {
    if (filters_spec == NULL || filters_spec[0] == '\0') {
        return NULL;
    }
    wchar_t *buf = NULL;
    size_t len = 0;
    size_t cap = 0;
    const char *cur = filters_spec;
    while (*cur != '\0') {
        const char *nl = strchr(cur, '\n');
        size_t line_len = nl != NULL ? (size_t)(nl - cur) : strlen(cur);
        if (line_len > 0) {
            const char *tab = (const char *)memchr(cur, '\t', line_len);
            if (tab != NULL) {
                size_t name_len = (size_t)(tab - cur);
                const char *exts = tab + 1;
                size_t exts_len = line_len - name_len - 1;
                if (exts_len > (SIZE_MAX - 4) / 3) {
                    free(buf);
                    return NULL;
                }
                char *name_u8 = (char *)malloc(name_len + 1);
                char *pat_u8 = (char *)malloc(exts_len * 3 + 4);
                int append_failed = 0;
                if (name_u8 != NULL && pat_u8 != NULL) {
                    memcpy(name_u8, cur, name_len);
                    name_u8[name_len] = '\0';
                    size_t ppos = 0;
                    size_t epos = 0;
                    while (epos < exts_len) {
                        size_t next = epos;
                        while (next < exts_len && exts[next] != ',') {
                            next++;
                        }
                        size_t elen = next - epos;
                        if (elen > 0) {
                            if (ppos > 0) {
                                pat_u8[ppos++] = ';';
                            }
                            pat_u8[ppos++] = '*';
                            pat_u8[ppos++] = '.';
                            memcpy(pat_u8 + ppos, exts + epos, elen);
                            ppos += elen;
                        }
                        epos = next + 1;
                    }
                    pat_u8[ppos] = '\0';
                    wchar_t *wname = vasa_wv2_utf8_to_wide(name_u8);
                    wchar_t *wpat = vasa_wv2_utf8_to_wide(pat_u8);
                    if (wname != NULL && wpat != NULL && wpat[0] != L'\0') {
                        wchar_t nul = L'\0';
                        if (!vasa_wv2_append_wide(&buf, &len, &cap, wname, wcslen(wname))
                            || !vasa_wv2_append_wide(&buf, &len, &cap, &nul, 1)
                            || !vasa_wv2_append_wide(&buf, &len, &cap, wpat, wcslen(wpat))
                            || !vasa_wv2_append_wide(&buf, &len, &cap, &nul, 1)) {
                            append_failed = 1;
                        }
                    }
                    free(wname);
                    free(wpat);
                }
                free(name_u8);
                free(pat_u8);
                if (append_failed) {
                    free(buf);
                    return NULL;
                }
            }
        }
        if (nl == NULL) {
            break;
        }
        cur = nl + 1;
    }
    if (buf != NULL && len > 0) {
        buf[len++] = L'\0';
    } else {
        free(buf);
        buf = NULL;
    }
    return buf;
}

void *vasa_wv2_mbox_run_file_dialog(
    void *mbox,
    int32_t action,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filters_spec
) {
    if (action < 0 || action > 2) {
        return NULL;
    }
    HWND owner = NULL;
    if (mbox != NULL) {
        vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
        if (m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
            return NULL;
        }
        owner = m->hwnd;
    }
    wchar_t *wtitle = (title != NULL && title[0] != '\0') ? vasa_wv2_utf8_to_wide(title) : NULL;
    wchar_t *wdir = (default_dir != NULL && default_dir[0] != '\0') ? vasa_wv2_utf8_to_wide(default_dir) : NULL;
    char *result = NULL;

    if (action == 2) {
        BROWSEINFOW bi = {0};
        bi.hwndOwner = owner;
        bi.lpszTitle = wtitle;
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        if (wdir != NULL) {
            bi.lpfn = vasa_wv2_browse_cb;
            bi.lParam = (LPARAM)wdir;
        }
        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl != NULL) {
            wchar_t path[MAX_PATH];
            if (SHGetPathFromIDListW(pidl, path)) {
                result = vasa_wv2_wide_to_utf8(path);
            }
            CoTaskMemFree(pidl);
        }
        free(wtitle);
        free(wdir);
        return result;
    }

    wchar_t *file_buf = (wchar_t *)calloc(32768, sizeof(wchar_t));
    if (file_buf == NULL) {
        free(wtitle);
        free(wdir);
        return NULL;
    }
    if (action == 1 && default_name != NULL && default_name[0] != '\0') {
        wchar_t *wname = vasa_wv2_utf8_to_wide(default_name);
        if (wname != NULL) {
            size_t copy_n = wcslen(wname);
            if (copy_n >= 32768) {
                copy_n = 32767;
            }
            memcpy(file_buf, wname, copy_n * sizeof(wchar_t));
            file_buf[copy_n] = L'\0';
            free(wname);
        }
    }
    wchar_t *wfilter = vasa_wv2_build_filter_str(filters_spec);
    OPENFILENAMEW ofn = {0};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = 32768;
    ofn.lpstrFilter = wfilter;
    ofn.nFilterIndex = wfilter != NULL ? 1 : 0;
    ofn.lpstrTitle = wtitle;
    ofn.lpstrInitialDir = wdir;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR
        | (action == 0 ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT);
    BOOL ok = (action == 0) ? GetOpenFileNameW(&ofn) : GetSaveFileNameW(&ofn);
    if (ok) {
        result = vasa_wv2_wide_to_utf8(file_buf);
    }
    free(wfilter);
    free(file_buf);
    free(wtitle);
    free(wdir);
    return result;
}

void *vasa_wv2_clipboard_read(void) {
    if (!OpenClipboard(NULL)) {
        return NULL;
    }
    char *out = NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h != NULL) {
        LPCWSTR ws = (LPCWSTR)GlobalLock(h);
        if (ws != NULL) {
            out = vasa_wv2_wide_to_utf8(ws);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

int32_t vasa_wv2_clipboard_write(const char *text) {
    if (text == NULL) {
        return 0;
    }
    wchar_t *ws = vasa_wv2_utf8_to_wide(text);
    if (ws == NULL) {
        return 0;
    }
    size_t chars = wcslen(ws) + 1;
    if (chars > SIZE_MAX / sizeof(wchar_t)) {
        free(ws);
        return 0;
    }
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, chars * sizeof(wchar_t));
    if (hmem == NULL) {
        free(ws);
        return 0;
    }
    void *dst = GlobalLock(hmem);
    if (dst == NULL) {
        GlobalFree(hmem);
        free(ws);
        return 0;
    }
    memcpy(dst, ws, chars * sizeof(wchar_t));
    GlobalUnlock(hmem);
    free(ws);

    if (!OpenClipboard(NULL)) {
        GlobalFree(hmem);
        return 0;
    }
    if (!EmptyClipboard()) {
        CloseClipboard();
        GlobalFree(hmem);
        return 0;
    }
    if (SetClipboardData(CF_UNICODETEXT, hmem) == NULL) {
        CloseClipboard();
        GlobalFree(hmem);
        return 0;
    }
    CloseClipboard();
    return 1;
}

int32_t vasa_wv2_owned_str_len(const void *ptr) {
    if (ptr == NULL) {
        return -1;
    }
    size_t len = strlen((const char *)ptr);
    return len > (size_t)INT32_MAX ? INT32_MAX : (int32_t)len;
}

int32_t vasa_wv2_owned_str_copy(const void *ptr, uint8_t *out, uint64_t cap) {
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

void vasa_wv2_owned_str_free(void *ptr) {
    free(ptr);
}

void vasa_wv2_mbox_focus(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    m->visible = 1;
    ShowWindow(m->hwnd, SW_SHOW);
    SetForegroundWindow(m->hwnd);
    SetFocus(m->hwnd);
    if (m->controller != NULL) {
        m->controller->lpVtbl->put_IsVisible(m->controller, TRUE);
        m->controller->lpVtbl->MoveFocus(m->controller, 0);
    }
}

int32_t vasa_wv2_mbox_get_size(const void *mbox, int32_t *out_w, int32_t *out_h) {
    const vasa_wv2_mbox_t *m = (const vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->hwnd == NULL || out_w == NULL || out_h == NULL || vasa_wv2_mbox_closed(mbox)) {
        return 0;
    }
    RECT rc;
    if (!GetClientRect(m->hwnd, &rc)) {
        return 0;
    }
    *out_w = (int32_t)(rc.right - rc.left);
    *out_h = (int32_t)(rc.bottom - rc.top);
    return 1;
}

int32_t vasa_wv2_mbox_set_init_script(
    void *mbox,
    const char *script,
    const char *allow_patterns_nl
) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->webview == NULL || script == NULL || vasa_wv2_mbox_closed(m)) {
        return 0;
    }
    char **allow_vec = NULL;
    size_t count = 0;
    int restrict_flag = 0;
    if (allow_patterns_nl != NULL) {
        restrict_flag = 1;
        char *buf = vasa_wv2_strdup(allow_patterns_nl);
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
                allow_vec[count] = vasa_wv2_strdup(cur);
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

    EnterCriticalSection(&m->lock);
    vasa_wv2_clear_allow_patterns_locked(m);
    m->allow_patterns = allow_vec;
    m->allow_count = count;
    m->restrict_origins = restrict_flag;
    LPWSTR old_sid = m->init_script_id;
    m->init_script_id = NULL;
    m->desired_script_gen++;
    uint64_t next_gen = m->desired_script_gen;
    vasa_wv2_com_sink_t *old_sink = m->sink_script_added;
    vasa_wv2_com_sink_t *new_sink = vasa_wv2_alloc_sink(&g_vtbl_script_added, m, &VASA_IID_SCRIPT_ADDED, next_gen);
    m->sink_script_added = new_sink;
    LeaveCriticalSection(&m->lock);

    if (old_sink != NULL) {
        ((const VasaUnknownVtbl *)old_sink->lpVtbl)->Release((IUnknown *)old_sink);
    }
    if (old_sid != NULL) {
        m->webview->lpVtbl->RemoveScriptToExecuteOnDocumentCreated(m->webview, old_sid);
        CoTaskMemFree(old_sid);
    }

    wchar_t *ws = vasa_wv2_utf8_to_wide(script);
    if (ws == NULL) {
        return 0;
    }
    HRESULT hr = m->webview->lpVtbl->AddScriptToExecuteOnDocumentCreated(m->webview, ws, new_sink);
    free(ws);
    return SUCCEEDED(hr) ? 1 : 0;
}

void vasa_wv2_mbox_set_nav_intercept(void *mbox, int32_t enabled) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m != NULL) {
        m->intercept_nav = enabled ? 1 : 0;
    }
}

int32_t vasa_wv2_mbox_peek_nav_len(const void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    int32_t r = (m->nav_head != NULL && m->nav_head->uri != NULL) ? (int32_t)strlen(m->nav_head->uri) : -1;
    LeaveCriticalSection(&m->lock);
    return r;
}

int32_t vasa_wv2_mbox_peek_nav_kind(const void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    int32_t r = (m->nav_head != NULL) ? m->nav_head->kind : -1;
    LeaveCriticalSection(&m->lock);
    return r;
}

int32_t vasa_wv2_mbox_peek_nav_into(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    if (m->nav_head == NULL || m->nav_head->uri == NULL) {
        LeaveCriticalSection(&m->lock);
        return -1;
    }
    size_t n = strlen(m->nav_head->uri);
    if (n > (size_t)cap || n > (size_t)INT32_MAX) {
        LeaveCriticalSection(&m->lock);
        return -1;
    }
    memcpy(out, m->nav_head->uri, n);
    LeaveCriticalSection(&m->lock);
    return (int32_t)n;
}

void vasa_wv2_mbox_resolve_nav(void *mbox, int32_t decision_code) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    EnterCriticalSection(&m->lock);
    vasa_wv2_nav_node_t *nv = m->nav_head;
    if (nv != NULL) {
        m->nav_head = nv->next;
        if (m->nav_head == NULL) {
            m->nav_tail = NULL;
        }
    }
    LeaveCriticalSection(&m->lock);
    if (nv == NULL) {
        return;
    }
    if (decision_code == 0 && nv->uri != NULL && m->webview != NULL && !vasa_wv2_mbox_closed(m)) {
        vasa_wv2_bypass_node_t *bp = (vasa_wv2_bypass_node_t *)calloc(1, sizeof(vasa_wv2_bypass_node_t));
        if (bp != NULL) {
            bp->uri = vasa_wv2_strdup(nv->uri);
            if (bp->uri == NULL) {
                free(bp);
                bp = NULL;
            }
        }
        if (bp != NULL) {
            EnterCriticalSection(&m->lock);
            if (m->bypass_tail != NULL) {
                m->bypass_tail->next = bp;
            } else {
                m->bypass_head = bp;
            }
            m->bypass_tail = bp;
            LeaveCriticalSection(&m->lock);
        }
        wchar_t *wtarget = vasa_wv2_translate_to_internal_wide(nv->uri);
        HRESULT nav_hr = E_FAIL;
        if (wtarget != NULL) {
            nav_hr = m->webview->lpVtbl->Navigate(m->webview, wtarget);
            free(wtarget);
        }
        if (FAILED(nav_hr) && bp != NULL) {
            EnterCriticalSection(&m->lock);
            vasa_wv2_bypass_node_t *prev = NULL;
            vasa_wv2_bypass_node_t *cur = m->bypass_head;
            while (cur != NULL) {
                if (cur == bp) {
                    if (prev != NULL) {
                        prev->next = cur->next;
                    } else {
                        m->bypass_head = cur->next;
                    }
                    if (m->bypass_tail == cur) {
                        m->bypass_tail = prev;
                    }
                    free(cur->uri);
                    free(cur);
                    break;
                }
                prev = cur;
                cur = cur->next;
            }
            LeaveCriticalSection(&m->lock);
        }
    } else if (decision_code == 2 && nv->uri != NULL && vasa_wv2_is_safe_external_utf8(nv->uri)) {
        wchar_t *wurl = vasa_wv2_utf8_to_wide(nv->uri);
        if (wurl != NULL) {
            ShellExecuteW(NULL, L"open", wurl, NULL, NULL, SW_SHOWNORMAL);
            free(wurl);
        }
    }
    free(nv->uri);
    free(nv);
}

int32_t vasa_wv2_mbox_copy_token(const void *mbox, uint8_t *out, uint64_t cap) {
    const vasa_wv2_mbox_t *m = (const vasa_wv2_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap < 64) {
        return -1;
    }
    memcpy(out, m->ipc_token, 64);
    return 64;
}

int32_t vasa_wv2_mbox_closed(const void *mbox) {
    const vasa_wv2_mbox_t *m = (const vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return 1;
    }
    return atomic_load_explicit(&m->closed, memory_order_acquire)
        || atomic_load_explicit(&m->released, memory_order_acquire);
}

int32_t vasa_wv2_mbox_live(const void *mbox) {
    const vasa_wv2_mbox_t *m = (const vasa_wv2_mbox_t *)mbox;
    if (m == NULL || vasa_wv2_mbox_closed(mbox)) {
        return 0;
    }
    return (m->webview != NULL && m->hwnd != NULL) ? 1 : 0;
}

int32_t vasa_wv2_mbox_current_uri_len(const void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || vasa_wv2_mbox_closed(mbox)) {
        return 0;
    }
    if (m->webview != NULL) {
        LPWSTR wsrc = NULL;
        if (SUCCEEDED(m->webview->lpVtbl->get_Source(m->webview, &wsrc)) && wsrc != NULL) {
            char *raw = vasa_wv2_wide_to_utf8(wsrc);
            CoTaskMemFree(wsrc);
            char *ext = vasa_wv2_translate_from_internal_uri(raw);
            free(raw);
            int32_t n = ext != NULL ? (int32_t)strlen(ext) : 0;
            free(ext);
            return n;
        }
    }
    EnterCriticalSection(&m->lock);
    int32_t n = m->current_uri != NULL ? (int32_t)strlen(m->current_uri) : 0;
    LeaveCriticalSection(&m->lock);
    return n;
}

int32_t vasa_wv2_mbox_copy_current_uri(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0 || vasa_wv2_mbox_closed(mbox)) {
        return 0;
    }
    if (m->webview != NULL) {
        LPWSTR wsrc = NULL;
        if (SUCCEEDED(m->webview->lpVtbl->get_Source(m->webview, &wsrc)) && wsrc != NULL) {
            char *raw = vasa_wv2_wide_to_utf8(wsrc);
            CoTaskMemFree(wsrc);
            char *ext = vasa_wv2_translate_from_internal_uri(raw);
            free(raw);
            int32_t r = 0;
            if (ext != NULL) {
                size_t n = strlen(ext);
                if (n <= (size_t)cap && n <= (size_t)INT32_MAX) {
                    memcpy(out, ext, n);
                    r = (int32_t)n;
                }
                free(ext);
            }
            return r;
        }
    }
    EnterCriticalSection(&m->lock);
    size_t n = m->current_uri != NULL ? strlen(m->current_uri) : 0;
    int32_t r = 0;
    if (n > 0 && n <= (size_t)cap && n <= (size_t)INT32_MAX) {
        memcpy(out, m->current_uri, n);
        r = (int32_t)n;
    }
    LeaveCriticalSection(&m->lock);
    return r;
}

int32_t vasa_wv2_mbox_peek_len(const void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    int32_t r = (m->ipc_head != NULL && m->ipc_head->msg != NULL) ? (int32_t)strlen(m->ipc_head->msg) : -1;
    LeaveCriticalSection(&m->lock);
    return r;
}

uint64_t vasa_wv2_mbox_peek_nav_id(const void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return 0;
    }
    EnterCriticalSection(&m->lock);
    uint64_t r = m->ipc_head != NULL ? m->ipc_head->nav_id : 0;
    LeaveCriticalSection(&m->lock);
    return r;
}

int32_t vasa_wv2_mbox_peek_origin_len(const void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    int32_t r = (m->ipc_head != NULL && m->ipc_head->origin != NULL) ? (int32_t)strlen(m->ipc_head->origin) : -1;
    LeaveCriticalSection(&m->lock);
    return r;
}

int32_t vasa_wv2_mbox_copy_origin(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    if (m->ipc_head == NULL || m->ipc_head->origin == NULL) {
        LeaveCriticalSection(&m->lock);
        return -1;
    }
    size_t n = strlen(m->ipc_head->origin);
    if (n > (size_t)cap || n > (size_t)INT32_MAX) {
        LeaveCriticalSection(&m->lock);
        return -1;
    }
    memcpy(out, m->ipc_head->origin, n);
    LeaveCriticalSection(&m->lock);
    return (int32_t)n;
}

int32_t vasa_wv2_mbox_pop_into(void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    vasa_wv2_ipc_node_t *node = m->ipc_head;
    if (node == NULL) {
        LeaveCriticalSection(&m->lock);
        return -1;
    }
    m->ipc_head = node->next;
    if (m->ipc_head == NULL) {
        m->ipc_tail = NULL;
    }
    LeaveCriticalSection(&m->lock);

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

int32_t vasa_wv2_mbox_peek_uri_len(const void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    int32_t r = (m->uri_head != NULL && m->uri_head->uri != NULL) ? (int32_t)strlen(m->uri_head->uri) : -1;
    LeaveCriticalSection(&m->lock);
    return r;
}

int32_t vasa_wv2_mbox_peek_uri_into(const void *mbox, uint8_t *out, uint64_t cap) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || out == NULL || cap == 0) {
        return -1;
    }
    EnterCriticalSection(&m->lock);
    if (m->uri_head == NULL || m->uri_head->uri == NULL) {
        LeaveCriticalSection(&m->lock);
        return -1;
    }
    size_t n = strlen(m->uri_head->uri);
    if (n > (size_t)cap || n > (size_t)INT32_MAX) {
        LeaveCriticalSection(&m->lock);
        return -1;
    }
    memcpy(out, m->uri_head->uri, n);
    LeaveCriticalSection(&m->lock);
    return (int32_t)n;
}

void vasa_wv2_mbox_reply_uri(
    void *mbox,
    uint16_t status,
    const char *mime,
    const uint8_t *body,
    uint64_t len
) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return;
    }
    EnterCriticalSection(&m->lock);
    vasa_wv2_uri_node_t *u = m->uri_head;
    if (u != NULL) {
        m->uri_head = u->next;
        if (m->uri_head == NULL) {
            m->uri_tail = NULL;
        }
    }
    LeaveCriticalSection(&m->lock);
    if (u == NULL) {
        return;
    }

    if (m->env != NULL && u->args != NULL && !vasa_wv2_mbox_closed(m)) {
        const char *mtype = (mime != NULL && mime[0] != '\0') ? mime : "application/octet-stream";
        int bad_mime = strlen(mtype) > 256 || strchr(mtype, '\r') != NULL || strchr(mtype, '\n') != NULL;
        int oversized = len > (uint64_t)UINT_MAX;
        UINT byte_len = (oversized || bad_mime) ? 0 : (UINT)len;
        int final_status = (oversized || bad_mime) ? 400 : (int)status;
        const char *final_mime = bad_mime ? "text/plain; charset=utf-8" : mtype;
        const uint8_t *final_body = (oversized || bad_mime) ? (const uint8_t *)"invalid response" : body;
        if (oversized || bad_mime) {
            byte_len = 16;
        }
        IStream *stream = SHCreateMemStream(final_body, byte_len);
        char hdr_utf8[512];
        int n_hdr = _snprintf(
            hdr_utf8,
            sizeof(hdr_utf8),
            "Content-Type: %s\r\nX-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\nAccess-Control-Allow-Origin: https://vasa.localhost\r\n",
            final_mime
        );
        if (n_hdr < 0 || (size_t)n_hdr >= sizeof(hdr_utf8)) {
            _snprintf(
                hdr_utf8,
                sizeof(hdr_utf8),
                "Content-Type: application/octet-stream\r\nX-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\nAccess-Control-Allow-Origin: https://vasa.localhost\r\n"
            );
        }
        hdr_utf8[sizeof(hdr_utf8) - 1] = '\0';
        wchar_t *whdr = vasa_wv2_utf8_to_wide(hdr_utf8);
        LPCWSTR reason = (final_status == 200) ? L"OK" : ((final_status == 404) ? L"Not Found" : L"Response");
        ICoreWebView2WebResourceResponse *resp = NULL;
        if (SUCCEEDED(m->env->lpVtbl->CreateWebResourceResponse(
                m->env, stream, final_status, reason, whdr != NULL ? whdr : L"", &resp)) && resp != NULL) {
            u->args->lpVtbl->put_Response(u->args, resp);
            resp->lpVtbl->Release((IUnknown *)resp);
        }
        free(whdr);
        if (stream != NULL) {
            stream->lpVtbl->Release(stream);
        }
    }
    if (u->deferral != NULL) {
        u->deferral->lpVtbl->Complete(u->deferral);
        u->deferral->lpVtbl->Release(u->deferral);
    }
    if (u->args != NULL) {
        u->args->lpVtbl->Release(u->args);
    }
    free(u->uri);
    free(u);
}

void vasa_wv2_mbox_reject_uri(void *mbox, const char *message) {
    (void)message;
    vasa_wv2_mbox_reply_uri(mbox, 400, "text/plain; charset=utf-8", (const uint8_t *)"rejected", 8);
}

void vasa_wv2_mbox_eval_js(void *mbox, const char *script, uint64_t len) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || m->webview == NULL || script == NULL || len == 0 || len > (uint64_t)INT32_MAX || vasa_wv2_mbox_closed(m)) {
        return;
    }
    size_t actual_len = vasa_wv2_bounded_strlen(script, len);
    if (actual_len == 0) {
        return;
    }
    wchar_t *ws = vasa_wv2_utf8n_to_wide(script, actual_len);
    if (ws != NULL) {
        m->webview->lpVtbl->ExecuteScript(m->webview, ws, NULL);
        free(ws);
    }
}

void vasa_wv2_mbox_eval_js_for_nav(
    void *mbox,
    uint64_t expected_nav_id,
    const char *script,
    uint64_t len
) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL || vasa_wv2_mbox_closed(m)) {
        return;
    }
    if (!atomic_load_explicit(&m->load_committed, memory_order_acquire)) {
        return;
    }
    if (expected_nav_id != 0 && atomic_load_explicit(&m->nav_id, memory_order_acquire) != expected_nav_id) {
        return;
    }
    vasa_wv2_mbox_eval_js(mbox, script, len);
}

int32_t vasa_wv2_mbox_pump_async(void *mbox) {
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (m == NULL) {
        return 1;
    }
    if (atomic_load_explicit(&m->close_requested, memory_order_acquire)) {
        if (m->handle_id != 0) {
            vasa_wv2_handle_close(m->handle_id);
        }
        return 1;
    }
    return 0;
}

void vasa_wv2_pump_events(int32_t blocking) {
    MSG msg;
    if (!PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (blocking) {
            MsgWaitForMultipleObjects(0, NULL, FALSE, 25, QS_ALLINPUT);
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        return;
    }
    do {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    } while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE));
}

void *vasa_wv2_loop_new(void) {
    vasa_wv2_ensure_globals();
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)calloc(1, sizeof(vasa_wv2_loop_t));
    if (lp == NULL) {
        return NULL;
    }
    InitializeCriticalSection(&lp->lock);
    atomic_init(&lp->ref_count, 1);
    lp->next_id = 1;
    return lp;
}

void vasa_wv2_loop_free(void *loop) {
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)loop;
    if (lp == NULL) {
        return;
    }
    atomic_store_explicit(&lp->freed, 1, memory_order_release);
    EnterCriticalSection(&lp->lock);
    vasa_wv2_loop_slot_t *old_slots = lp->slots;
    size_t old_count = lp->slot_count;
    lp->slots = NULL;
    lp->slot_count = 0;
    lp->slot_cap = 0;
    while (lp->evt_head != NULL) {
        vasa_wv2_loop_evt_t *ev = lp->evt_head;
        lp->evt_head = ev->next;
        free(ev);
    }
    lp->evt_tail = NULL;
    LeaveCriticalSection(&lp->lock);

    for (size_t i = 0; i < old_count; i++) {
        vasa_wv2_mbox_t *sm = old_slots[i].mbox;
        if (sm != NULL) {
            sm->loop = NULL;
            sm->loop_window_id = 0;
            vasa_wv2_shutdown_widgets(sm);
            vasa_wv2_mbox_release_ref(sm);
            vasa_wv2_loop_release(lp);
        }
    }
    free(old_slots);
    vasa_wv2_loop_release(lp);
}

uint64_t vasa_wv2_loop_attach(void *loop, void *mbox) {
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)loop;
    vasa_wv2_mbox_t *m = (vasa_wv2_mbox_t *)mbox;
    if (lp == NULL || m == NULL || atomic_load_explicit(&lp->freed, memory_order_acquire)
        || vasa_wv2_mbox_closed(m) || m->loop != NULL) {
        return 0;
    }
    EnterCriticalSection(&lp->lock);
    if (lp->slot_count == lp->slot_cap) {
        size_t next_cap = lp->slot_cap == 0 ? 8 : lp->slot_cap * 2;
        vasa_wv2_loop_slot_t *grown = (vasa_wv2_loop_slot_t *)realloc(
            lp->slots, next_cap * sizeof(vasa_wv2_loop_slot_t));
        if (grown == NULL) {
            LeaveCriticalSection(&lp->lock);
            return 0;
        }
        lp->slots = grown;
        lp->slot_cap = next_cap;
    }
    uint64_t wid = lp->next_id++;
    if (lp->next_id == 0) {
        lp->next_id = 1;
    }
    vasa_wv2_mbox_retain(m);
    vasa_wv2_loop_retain(lp);
    m->loop = lp;
    m->loop_window_id = wid;
    lp->slots[lp->slot_count].id = wid;
    lp->slots[lp->slot_count].mbox = m;
    lp->slot_count++;
    LeaveCriticalSection(&lp->lock);
    return wid;
}

void *vasa_wv2_loop_window_mbox(void *loop, uint64_t window_id) {
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)loop;
    if (lp == NULL || window_id == 0 || atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return NULL;
    }
    EnterCriticalSection(&lp->lock);
    vasa_wv2_mbox_t *found = NULL;
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == window_id) {
            found = lp->slots[i].mbox;
            if (found != NULL && atomic_load_explicit(&found->released, memory_order_acquire)) {
                found = NULL;
            }
            break;
        }
    }
    LeaveCriticalSection(&lp->lock);
    return found;
}

static void vasa_wv2_loop_strip_window_evts_locked(vasa_wv2_loop_t *lp, uint64_t window_id) {
    vasa_wv2_loop_evt_t *prev = NULL;
    vasa_wv2_loop_evt_t *cur = lp->evt_head;
    while (cur != NULL) {
        vasa_wv2_loop_evt_t *next = cur->next;
        if (cur->window_id == window_id) {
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

int32_t vasa_wv2_loop_close_window(void *loop, uint64_t window_id) {
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)loop;
    if (lp == NULL || window_id == 0 || atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return 0;
    }
    vasa_wv2_mbox_t *m = NULL;
    EnterCriticalSection(&lp->lock);
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == window_id) {
            m = lp->slots[i].mbox;
            lp->slots[i] = lp->slots[lp->slot_count - 1];
            lp->slot_count--;
            if (m != NULL) {
                m->loop = NULL;
                m->loop_window_id = 0;
            }
            vasa_wv2_loop_strip_window_evts_locked(lp, window_id);
            vasa_wv2_loop_evt_t *ev = (vasa_wv2_loop_evt_t *)calloc(1, sizeof(vasa_wv2_loop_evt_t));
            if (ev != NULL) {
                ev->window_id = window_id;
                ev->kind = VASA_EVT_DESTROYED;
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
    LeaveCriticalSection(&lp->lock);
    if (m == NULL) {
        return 0;
    }
    vasa_wv2_shutdown_widgets(m);
    vasa_wv2_mbox_release_ref(m);
    vasa_wv2_loop_release(lp);
    return 1;
}

int32_t vasa_wv2_loop_discard_window(void *loop, uint64_t window_id) {
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)loop;
    if (lp == NULL || window_id == 0 || atomic_load_explicit(&lp->freed, memory_order_acquire)) {
        return 0;
    }
    vasa_wv2_mbox_t *m = NULL;
    EnterCriticalSection(&lp->lock);
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].id == window_id) {
            m = lp->slots[i].mbox;
            lp->slots[i] = lp->slots[lp->slot_count - 1];
            lp->slot_count--;
            if (m != NULL) {
                m->loop = NULL;
                m->loop_window_id = 0;
            }
            vasa_wv2_loop_strip_window_evts_locked(lp, window_id);
            break;
        }
    }
    LeaveCriticalSection(&lp->lock);
    if (m == NULL) {
        return 0;
    }
    vasa_wv2_mbox_release_ref(m);
    vasa_wv2_loop_release(lp);
    return 1;
}

uint64_t vasa_wv2_loop_window_count(const void *loop) {
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)loop;
    if (lp == NULL) {
        return 0;
    }
    EnterCriticalSection(&lp->lock);
    uint64_t cnt = 0;
    for (size_t i = 0; i < lp->slot_count; i++) {
        if (lp->slots[i].mbox != NULL && !vasa_wv2_mbox_closed(lp->slots[i].mbox)) {
            cnt++;
        }
    }
    LeaveCriticalSection(&lp->lock);
    return cnt;
}

int32_t vasa_wv2_loop_pump_async(void *loop) {
    (void)loop;
    return 0;
}

int32_t vasa_wv2_loop_poll_evt(
    void *loop,
    uint64_t *out_window_id,
    int32_t *out_kind,
    int32_t *out_arg0,
    int32_t *out_arg1
) {
    vasa_wv2_loop_t *lp = (vasa_wv2_loop_t *)loop;
    if (lp == NULL || out_window_id == NULL || out_kind == NULL || out_arg0 == NULL || out_arg1 == NULL) {
        return 0;
    }
    EnterCriticalSection(&lp->lock);
    vasa_wv2_loop_evt_t *ev = lp->evt_head;
    if (ev != NULL) {
        lp->evt_head = ev->next;
        if (lp->evt_head == NULL) {
            lp->evt_tail = NULL;
        }
    }
    LeaveCriticalSection(&lp->lock);
    if (ev == NULL) {
        return 0;
    }
    *out_window_id = ev->window_id;
    *out_kind = ev->kind;
    *out_arg0 = ev->arg0;
    *out_arg1 = ev->arg1;
    free(ev);
    return 1;
}
