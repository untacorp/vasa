# `vasa`

Lightweight **Tauri-style WebView desktop app framework** for **Blood (`v0.0.25`)**, pairing native OS WebViews with a capability-checked Blood backend and C ABI bindings verified by [`untacorp/blood-bindgen`](https://github.com/untacorp/blood-bindgen).

> [!NOTE]
> `vasa` is in early active development (`v0.1.0-dev`). Linux support uses GTK 3 + WebKit2GTK 4.1 (`webkit2gtk-4.1`); macOS (`WKWebView`) and Windows (`WebView2`) backends are planned behind the same `vasa.core` + `WebViewHost` service boundary.

## Architecture

Instead of bundling a separate browser engine like Electron, `vasa` attaches Blood logic directly to the host OS WebView:

- [`pkg/core`](pkg/core/package.blood) (`vasa.core`, `caps: []`): Pure window configuration (`WindowConfig`), capability ACLs (`CapabilityPolicy`, glob command allowlists), `@derive(std.Json)` IPC request/response wire types (`InvokeRequest`, `InvokeResponse`), safe JS runtime bridge (`init_script`), asset path traversal sanitizer (`sanitize_asset_path`), and MIME resolver.
- [`pkg/webkit`](pkg/webkit/package.blood) (`vasa.webkit`): Isolated GTK 3 + WebKit2GTK 4.1 FFI boundary (`sys.blood`, audited against `/usr/include/webkitgtk-4.1/webkit2/webkit2.h` via `blood-bindgen check --strict`) and Blood `WebViewHost` service with both `WebViewHost.Fake` (headless unit testing without X11/Wayland) and `WebViewHost.GtkWebKit` (native desktop window + WebView IPC loop).
- [`app/vasa`](app/vasa/package.blood) (`vasa`, entry `vasa.cli.main`): Project CLI (`vasa new`, `vasa doctor`).
- [`examples/hello_vasa`](examples/hello_vasa/README.md): Complete runnable desktop app with an interactive HTML/CSS/JS UI invoking Blood commands via `window.vasa.invoke(...)`.

See [`docs/architecture.md`](docs/architecture.md) for IPC protocol details, memory/FFI ownership rules, and security invariants.

## Prerequisites

- **Blood toolchain:** `0.0.25` (pinned in [`workspace.blood`](workspace.blood)) and `clang`
- **Linux WebView libraries:** `webkit2gtk-4.1` and `gtk+-3.0` (Ubuntu/Debian: `libwebkit2gtk-4.1-dev libgtk-3-dev`)

## Build & Verify

```sh
blood check
blood lint
blood test
blood build vasa.cli.main -o ./vasa
./vasa --version
```

Check host WebView dependencies or scaffold a new app:

```sh
./vasa doctor
./vasa new my-desktop-app
```

Run the included desktop app example (requires X11/Wayland display):

```sh
blood run hello_vasa.main
```

## Minimal Example

```blood
namespace app

pub fn main() -> u8 {
    let config = vasa.core.WindowConfig { title: "Hello Vasa", width: 900, height: 600 }
    let policy = vasa.core.CapabilityPolicy { allow_all: false, allowed_cmds: ["greet"] }
    let html = "<h1>Hello from WebKitGTK</h1><script>window.vasa.invoke('greet', 'Blood').then(console.log)</script>"

    provide {
        vasa.webkit.cabi.BridgeSys,
        vasa.webkit.cabi.WebKitSys,
        vasa.webkit.WebViewHost.GtkWebKit,
        std.mem.Arena,
    } {
        vasa.webkit.run_app(config, .Html(html), policy) { cmd, payload =>
            if cmd == "greet" { .Ok("Hello, ${payload}!") } else { .Err("unknown") }
        } catch {
            err => {
                dbg(vasa.core.Error.describe(err))
                return 1u8
            }
        }
    }
    0u8
}
```

## Related Projects

- [`untacorp/blood-bindgen`](https://github.com/untacorp/blood-bindgen) — Pure Blood C-to-Blood FFI generator and strict ABI auditor used to verify `pkg/webkit/sys.blood`.

## License

[`LICENSE`](LICENSE) — MIT License, matching the Blood ecosystem.
