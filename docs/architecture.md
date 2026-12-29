# `vasa` Architecture & Invariants

`vasa` combines Blood's compile-time `@derive` metaprogramming with explicit CLI codegen and an isolated OS WebView host service:

1. **Pure Core (`vasa.core`, `pkg/core`, `caps: []`)**
   - `WindowConfig`: validated window geometry, title, decorations, and developer-tools flags.
   - `CapabilityPolicy`: deny-by-default ACL covering both IPC command globs (`allowed_cmds`) and trusted normalized page origins (`allowed_origins`, defaulting to `["vasa://localhost"]`); `dispatch_ipc_with_origin` and `dispatch_ipc_json` both fail closed on origin unless `allow_all_origins` is explicitly enabled.
   - **Compile-Time Command Deriver (`@derive(vasa.core.Command)`):** `std.meta` `@deriver` inspects free Blood functions (`0` or `1` parameter, zero `needs`) and emits `Command_for_<fn>(move payload: str) -> Result<str, str>` wrappers with isolated JSON decode error handling (`std.json.decode` / `std.json.Bad.format`), `std.Json` result encoding, and `vasa.core.Error.describe` / `std.json.Bad.format` error forwarding. `CommandRouter` registers generated wrappers and synthesizes matching `CapabilityPolicy` ACLs.
   - **Origin + Frame + Navigation-Bound IPC Bridge (`window.vasa.invoke`):** Document-start script runs with `WEBKIT_USER_CONTENT_INJECT_TOP_FRAME` and binds a per-session random 64-hex `ipc_token` inside an unexposed IIFE closure; `bridge.c` drops any `window.webkit.messageHandlers.__vasa.postMessage` frame missing the token prefix (preventing untrusted subframe spoofing), attaches page URI + navigation ID (`nav_id`), and `eval_js_for_nav` checks both active `nav_id` and normalized origin before delivering Promise resolutions (`window.__vasa._resolve(...)`).
   - **Asset Path & Origin Guards:** `sanitize_asset_path` / `extract_vasa_asset_path` / `sanitize_bundle_path` reject control characters, backslashes, NUL/`%00`, `%2e`/`%2f`/`%5c` (including double-encoded sequences), and `..` traversal components; `extract_origin` validates scheme syntax, rejects userinfo/backslashes/`%`, and bounds ports to `1..=65535`.

2. **GTK 3 + WebKit2GTK 4.1 Backend (`vasa.webkit`, `pkg/webkit`)**
   - `sys.blood` binds the GTK 3 / WebKit2GTK 4.1 / GLib / `bridge.c` C ABI (`webkit2gtk-4.1`, `gtk-3`, `libsoup-3.0`, `gio-2.0`, `gobject-2.0`, `glib-2.0`, `javascriptcoregtk-4.1`) with zero distro-specific `-I` paths in `package.blood` and strict ABI verification via `blood-bindgen check --strict`.
   - Custom URI protocol `vasa://` registers through a dedicated `WebKitWebContext` with `webkit_security_manager_register_uri_scheme_as_secure` and `cors_enabled`; responses carry `X-Content-Type-Options: nosniff` and `Cross-Origin-Resource-Policy: same-origin` headers. `.Html(...)` loads in `run_app` / `run_app_with_assets` mount onto `vasa://localhost/index.html` instead of `about:blank`.
   - Refcounted `@repr(C)` `vasa_mbox_t` queues IPC, URI scheme requests, and pre-commit `eval_js` scripts safely across `load-changed` / `load-failed`, disconnecting GLib signals and failing open URI requests cleanly on shutdown.
   - `WebViewHost` service provides `WebViewHost.Fake` (headless unit tests) and `WebViewHost.GtkWebKit` (native desktop execution with locally scoped `std.mem.Arena` allocations).

3. **CLI & Codegen (`app/vasa`, `examples/hello_vasa`)**
   - `vasa new`: scaffolds a starter Blood WebView desktop app.
   - `vasa doctor`: probes host `blood`, `webkit2gtk-4.1`, and `gtk+-3.0` availability.
   - `vasa gen`: deterministically scans `@derive(vasa.core.Command)` + `@derive(std.Json)` contracts and static UI assets (`sanitize_bundle_path`), generating an embedded zero-IO `.blood` module (`bundled_assets()`), an ES module JS client (`vasa_api.js`), and TypeScript declarations (`vasa_api.d.ts`) atomically before writing files.
