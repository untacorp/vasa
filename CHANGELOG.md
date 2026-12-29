# Changelog

All notable changes to `vasa` are documented in this file.

## [Unreleased]

### Added
- Service-level `@derive(vasa.core.Api)` (`std.meta.DerivePlan.Items`) in [`pkg/core`](pkg/core/api.blood), emitting `<Service>.commands()`, `<Service>.policy()`, `<Service>.dispatch(cmd, payload) needs { <Service> }`, and adapter `layer <Service>.ApiRouter: vasa.core.ApiRouter needs { <Service> }`, plus `run_api` / `run_api_with` / `AppLoop.run_api` runners in [`pkg/webkit`](pkg/webkit/runtime.blood), `@derive(vasa.core.Api)` scanning in `vasa gen`, and upgraded [`examples/hello_vasa`](examples/hello_vasa/src/main.blood) / `vasa new`.
- Multi-window `AppLoop` (`vasa_loop_t` event hub, `WindowId`, `WindowEvent::{Resized, Focused, CloseRequested, Destroyed}`, `ControlFlow`, `close_on_request`, `AppLoop::{new, open_window, next_event, run, run_router, run_api, close_window, window_count}`), opaque handle-table UAF guard (`vasa_handle_*`), and dynamic window controls (`set_title`, `set_size`, `set_min_size`, `set_resizable`, `set_decorations`, `set_fullscreen`, `set_visible`, `focus`, `current_size`) in [`pkg/core`](pkg/core/window.blood) and [`pkg/webkit`](pkg/webkit/runtime.blood).
- Optional Tauri-style navigation/popup policy (`NavigationRequest`, `NavigationDecision`, `is_safe_external_uri`, `open_external_navigation`, `strict_app_only_navigation`, `run_app_with_navigation`, `run_router_with_navigation`) backed by WebKitGTK `decide-policy` and `gtk_show_uri_on_window` (`http://`/`https://`/`mailto:` only).
- Safe backend-to-frontend event emission (`render_emit_script`, `render_emit_json_script`, `emit_event`, `emit_json`), `window.vasa.on` unlisten handles / `window.vasa.once`, and thread-safe outbound event/close queue (`vasa_mbox_emit_js_async` + `g_main_context_wakeup` + `vasa_mbox_pump_async`) in [`pkg/webkit`](pkg/webkit/bridge.c).
- `vasa dev` watch/auto-codegen/restart CLI and modernized `vasa new` (with `--vasa-path` + `@derive(vasa.core.Command)` + `CommandRouter` + initial `vasa gen`) in [`app/vasa`](app/vasa/cli.blood).
- Compile-time `@derive(vasa.core.Command)` (`std.meta` `@deriver`) and `CommandRouter` in [`pkg/core`](pkg/core/command.blood) for typed JSON IPC wrappers and synthesized `CapabilityPolicy` ACLs.
- Custom `vasa://` URI protocol serving (`StaticAsset`, `AssetResponse`, `resolve_static_asset`, `sanitize_bundle_path`) with `WebKitSecurityManager` secure/CORS flags, `X-Content-Type-Options: nosniff`, and `Cross-Origin-Resource-Policy: same-origin` headers.
- Origin-, subframe token-, and navigation-checked IPC dispatch (`dispatch_ipc_with_origin`, `extract_origin`, `init_script_with_token`, `eval_js_for_nav`) with fail-closed behavior and `load-failed` script queue invalidation in [`pkg/webkit`](pkg/webkit/bridge.c).
- `vasa gen` subcommand in [`app/vasa`](app/vasa/cli.blood) to atomically generate embedded `.blood` static asset bundles (`bundled_assets()`), ES module `.js` wrappers, and TypeScript `.d.ts` declarations.
- Initial Pure (`caps: []`) [`pkg/core`](pkg/core/package.blood), GTK 3 + WebKit2GTK 4.1 [`pkg/webkit`](pkg/webkit/package.blood), `vasa new`/`vasa doctor` CLI, and interactive multi-file [`examples/hello_vasa`](examples/hello_vasa/README.md).
