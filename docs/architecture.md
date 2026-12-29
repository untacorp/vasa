# `vasa` Architecture & Invariants

`vasa` separates platform-independent application contracts from OS WebView FFI:

1. **Pure Core (`vasa.core`, `pkg/core`, `caps: []`)**
   - `WindowConfig`: validated window geometry, title, decorations, and developer-tools flags.
   - `CapabilityPolicy`: command allowlist evaluated before any user handler runs (`deny-by-default` when `allow_all == false`).
   - **IPC Bridge (`window.vasa.invoke`):** Frontend JavaScript calls `window.webkit.messageHandlers.__vasa.postMessage(JSON.stringify({ id, cmd, payload }))`. Responses are encoded via `std.json.encode(InvokeResponse)` and dispatched cleanly back to pending JS promises via `window.__vasa._resolve(...)`.
   - **Asset Path Guard:** `sanitize_asset_path` rejects NUL bytes, backslashes, and `..` traversal components before serving static frontend assets.

2. **GTK 3 + WebKit2GTK 4.1 Backend (`vasa.webkit`, `pkg/webkit`)**
   - `sys.blood` binds the narrow GTK/WebKit/JSC/GLib C ABI (`webkit2gtk-4.1`, `gtk-3`, `gobject-2.0`, `glib-2.0`, `javascriptcoregtk-4.1`) with **zero distro-specific `-I` paths** in `package.blood`, and is audited with `blood-bindgen check --strict` against `<webkit2/webkit2.h>`.
   - `IpcMailbox`: an `@repr(C)` queue allocated explicitly with `calloc`/`free` for the GTK event loop lifetime so GLib `"script-message-received::__vasa"` C callbacks only enqueue raw C strings on the main thread, while user Blood closures (with full captures and services!) drain and process requests inside `gtk_main_iteration_do(1)` in Blood stack frames.
   - `WebViewHost` service provides both `WebViewHost.Fake` (headless automated testing with zero display server) and `WebViewHost.GtkWebKit` (native window execution).

3. **CLI & Apps (`app/vasa`, `examples/hello_vasa`)**
   - `vasa new` scaffolds starter Blood desktop apps.
   - `vasa doctor` probes host `blood` and `pkg-config webkit2gtk-4.1 gtk+-3.0` availability.
