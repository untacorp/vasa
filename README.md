# `vasa`

Lightweight **Tauri-style WebView desktop app framework** for **Blood (`v0.0.25`)**, pairing native OS WebViews with a capability-checked Blood backend, compile-time `@derive(vasa.core.Command)` IPC wrappers, CLI asset/TS codegen (`vasa gen`), and C ABI bindings verified by [`untacorp/blood-bindgen`](https://github.com/untacorp/blood-bindgen).

> [!NOTE]
> `vasa` is in early active development (`v0.1.0-dev`). Linux support uses GTK 3 + WebKit2GTK 4.1 (`webkit2gtk-4.1`); macOS (`WKWebView`) and Windows (`WebView2`) backends are planned behind the same `vasa.core` + `WebViewHost` service boundary.

## Architecture

Instead of bundling a separate browser engine like Electron, `vasa` attaches Blood logic directly to the host OS WebView using Blood's `service`/`layer` system and `std.meta` compile-time derivers:

- [`pkg/core`](pkg/core/package.blood) (`vasa.core`, `caps: []`): Pure `WindowConfig`, `WindowId`, `WindowEvent`, `ControlFlow`, origin- and command-checked `CapabilityPolicy` ACLs, `@derive(vasa.core.Api)` (`service` -> `ApiRouter` layer) + `@derive(vasa.core.Command)` (`std.meta` derivers), `CommandRouter`, token-authenticated top-frame JS runtime bridge (`init_script_with_token`), strict `sanitize_asset_path` / `sanitize_bundle_path` / `extract_origin` guards, and `vasa://` static asset router (`resolve_static_asset`).
- [`pkg/webkit`](pkg/webkit/package.blood) (`vasa.webkit`): GTK 3 + WebKit2GTK 4.1 FFI boundary (`sys.blood`, audited against `bridge.h` and `/usr/include/webkitgtk-4.1/webkit2/webkit2.h` via `blood-bindgen check --strict`), refcounted C mailbox & handle table (`bridge.c`), secure `vasa://` URI protocol handler (`X-Content-Type-Options: nosniff`), navigation/origin-checked `eval_js_for_nav`, multi-window `AppLoop` + dynamic window controls, and `WebViewHost` service (`WebViewHost.Fake` + `WebViewHost.GtkWebKit`).
- [`app/vasa`](app/vasa/package.blood) (`vasa`, entry `vasa.cli.main`): Project CLI (`vasa new`, `vasa doctor`, `vasa gen`, `vasa dev`).
- [`examples/hello_vasa`](examples/hello_vasa/README.md): Multi-file HTML/CSS/ES-module desktop app served via `vasa://localhost/`, wired to a `@derive(vasa.core.Api)` `service` (`HelloApi`) and `vasa gen` bindings.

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

Check host WebView dependencies, scaffold a project, regenerate UI assets/bindings, or run the dev watcher:

```sh
./vasa doctor
./vasa new my-desktop-app
./vasa gen --src examples/hello_vasa/src --ui examples/hello_vasa/ui
./vasa dev --src examples/hello_vasa/src --ui examples/hello_vasa/ui --entry hello_vasa.main
```

Run the included desktop app example (requires X11/Wayland display):

```sh
blood run hello_vasa.main
```

## Minimal Example

```blood
namespace app

@derive(std.Json, Eq, Show)
pub struct GreetArgs {
    pub name: str
}

@derive(vasa.core.Api)
pub service AppApi {
    fn greet(args: GreetArgs) -> str;
}

pub layer AppApi.Live: AppApi {
    fn greet(args: GreetArgs) -> str {
        "Hello, ${args.name}!"
    }
}

pub fn main() -> u8 {
    let config = vasa.core.WindowConfig { title: "Hello Vasa", width: 900, height: 600 }
    let assets = [
        vasa.core.StaticAsset.from_text(
            "index.html",
            "<h1>Hello from WebKitGTK</h1><script>window.vasa.invoke('greet',{name:'Blood'}).then(console.log)</script>",
        ) catch { err => { dbg(vasa.core.Error.describe(err)); return 1u8 } },
    ]

    provide {
        AppApi.Live,
        AppApi.ApiRouter,
        vasa.webkit.cabi.BridgeSys,
        vasa.webkit.cabi.WebKitSys,
        vasa.webkit.WebViewHost.GtkWebKit,
        std.sys.SystemStdio,
    } {
        vasa.webkit.run_api(config, .Uri("vasa://localhost/index.html"), assets) catch {
            err => {
                std.sys.Stdio.eprintln(vasa.core.Error.describe(err))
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
