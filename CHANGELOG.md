# Changelog

All notable changes to `vasa` are documented in this file.

## [Unreleased]

### Added
- Pure (`caps: []`) [`pkg/core`](pkg/core/package.blood): `WindowConfig`, `CapabilityPolicy` ACLs, `@derive(std.Json)` IPC wire protocol, JS runtime bridge (`init_script`), asset path traversal guard, and MIME type resolver.
- GTK 3 + WebKit2GTK 4.1 platform backend [`pkg/webkit`](pkg/webkit/package.blood) with `blood-bindgen`-audited FFI bindings (`sys.blood`), `@repr(C)` `IpcMailbox` main-loop dispatch, and `WebViewHost.Fake` + `WebViewHost.GtkWebKit` service layers.
- CLI (`vasa new`, `vasa doctor`) in [`app/vasa`](app/vasa/package.blood) and interactive desktop example in [`examples/hello_vasa`](examples/hello_vasa/README.md).
