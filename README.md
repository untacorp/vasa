# `vasa`

Lightweight **Tauri-style WebView desktop app framework** for **Blood (`v0.0.25`)**, pairing native OS WebViews with a capability-checked Blood backend, compile-time `@derive(vasa.core.Api)` / `@derive(vasa.core.Command)` / `@derive(vasa.core.Event)` codegen, CLI asset/TS binding generation (`vasa gen`), OS bundle staging (`vasa build`), and C ABI bindings verified by [`untacorp/blood-bindgen`](https://github.com/untacorp/blood-bindgen).

> [!NOTE]
> `vasa` targets Linux (**GTK 3 + WebKit2GTK 4.1**), macOS (**Cocoa + `WKWebView`**), and Windows (**Win32 + Edge `WebView2`**) behind a single shared `vasa.runtime.WebViewHost` service contract.

## Architecture

Instead of bundling a separate browser engine like Electron, `vasa` attaches Blood logic directly to the host OS WebView using Blood's `service`/`layer` system and `std.meta` compile-time derivers:

- [`pkg/core`](pkg/core/package.blood) (`vasa.core`, `caps: []`): Pure `WindowConfig`, `WindowId`, `WindowEvent`, `ControlFlow`, native desktop contracts (`FileDialogOptions`, `FileFilter`, `app_data_dir`, `app_config_dir`), origin- and command-checked `CapabilityPolicy` ACLs, `@derive(vasa.core.Api)` / `@derive(vasa.core.Command)` / `@derive(vasa.core.Event)` derivers, `CommandRouter`, origin-gated top-frame JS runtime bridge (`init_script_for_origins` / `init_script_with_token`), strict path/origin guards (`sanitize_asset_path`, `sanitize_bundle_path`, `extract_origin`), and `vasa://` static asset router (`resolve_static_asset`).
- [`pkg/runtime`](pkg/runtime/package.blood) (`vasa.runtime`, `caps: []`): Pure cross-platform `WebViewHost` service, `WindowHandle`, headless `WebViewHost.Fake` driver, multi-window `AppLoop` (`broadcast_event`, `broadcast_json`), native dialogs/clipboard/window controls, `close_on_request`, and `run_app*` / `run_router*` / `run_api*` runners.
- [`pkg/webkit`](pkg/webkit/package.blood) (`vasa.webkit`): Linux GTK 3 + WebKit2GTK 4.1 backend (`GtkWebKit`, audited via `blood-bindgen check --strict` against `bridge.h` + system WebKit2GTK/GTK3 headers).
- [`pkg/wkwebview`](pkg/wkwebview/package.blood) (`vasa.wkwebview`): macOS Cocoa + `WKWebView` backend (`WKWebView`, Objective-C ARC `bridge_macos.m`, audited against `bridge_macos.h`).
- [`pkg/webview2`](pkg/webview2/package.blood) (`vasa.webview2`): Windows Win32 + Microsoft Edge `WebView2` backend (`WebView2`, pure C11 COM vtable `bridge_win.c`, audited against `bridge_win.h`).
- [`app/vasa`](app/vasa/package.blood) (`vasa`, entry `vasa.cli.main`): Project CLI (`vasa new`, `vasa doctor`, `vasa gen`, `vasa dev`, `vasa build`).
- [`examples/hello_vasa`](examples/hello_vasa/README.md): Minimal multi-file HTML/CSS/ES-module desktop app served via `vasa://localhost/`, wired cross-platform via `std.os.target()` to `@derive(vasa.core.Api)` (`HelloApi`) and `vasa gen` bindings.
- [`examples/vasa_studio`](examples/vasa_studio/README.md): Full-featured 2-window workspace + Telemetry Inspector app showcasing `AppLoop.open_api_window`, native Open/Save/Folder dialogs, OS clipboard sync, OS app directories, dynamic window controls, origin-gated navigation ACLs, and `@derive(vasa.core.Event)` typed event streaming (`onWorkspaceStateEvent` / `onTelemetryLogEvent`).

See [`docs/architecture.md`](docs/architecture.md) for IPC protocol details, memory/FFI ownership rules, and security invariants.

## Prerequisites

- **Blood toolchain:** `0.0.25` (pinned in [`workspace.blood`](workspace.blood)) and `clang`
- **Linux:** `webkit2gtk-4.1` and `gtk+-3.0` (Ubuntu/Debian: `libwebkit2gtk-4.1-dev libgtk-3-dev`)
- **macOS:** Xcode Command Line Tools (`Cocoa`, `WebKit`, `CoreGraphics` frameworks)
- **Windows:** Edge WebView2 Runtime + `WebView2Loader.dll` next to the executable at runtime (and Clang + Windows SDK to build)

## Build & Verify

```sh
blood check
blood lint
blood test
blood build vasa.cli.main -o ./vasa
./vasa --version
```

Check host WebView dependencies, scaffold a project, regenerate UI assets/bindings, run the dev watcher, or stage a release bundle:

```sh
./vasa doctor
./vasa new my-desktop-app
./vasa gen --src examples/hello_vasa/src --ui examples/hello_vasa/ui
./vasa dev --src examples/hello_vasa/src --ui examples/hello_vasa/ui --entry hello_vasa.main
./vasa build hello_vasa.main --manifest examples/hello_vasa/package.blood --src examples/hello_vasa/src --ui examples/hello_vasa/ui --name hello_vasa
```

Run the included desktop app examples (requires a desktop session / display):

```sh
blood run hello_vasa.main
blood run vasa_studio.main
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

pub fn run_ui(config: vasa.core.WindowConfig, assets: [vasa.core.StaticAsset]) -> u8 needs { vasa.runtime.WebViewHost, vasa.core.ApiRouter, std.sys.Stdio } {
    vasa.runtime.run_api(config, .Uri("vasa://localhost/index.html"), assets) catch {
        err => {
            std.sys.Stdio.eprintln(vasa.core.Error.describe(err))
            return 1u8
        }
    }
    0u8
}

pub fn main() -> u8 {
    let config = vasa.core.WindowConfig { title: "Hello Vasa", width: 900, height: 600 }
    let assets = [
        vasa.core.StaticAsset.from_text(
            "index.html",
            "<h1>Hello from Vasa</h1><script>window.vasa.invoke('greet',{name:'Blood'}).then(console.log)</script>",
        ) catch { err => { dbg(vasa.core.Error.describe(err)); return 1u8 } },
    ]

    provide {
        AppApi.Live,
        AppApi.ApiRouter,
        std.sys.SystemStdio,
    } {
        if std.os.target() is .Linux {
            provide { vasa.webkit.cabi.BridgeSys, vasa.webkit.cabi.WebKitSys, vasa.webkit.GtkWebKit } {
                run_ui(config, assets)
            }
        } else if std.os.target() is .MacOs {
            provide { vasa.wkwebview.cabi.WKBridgeSys, vasa.wkwebview.WKWebView } {
                run_ui(config, assets)
            }
        } else {
            provide { vasa.webview2.cabi.WebView2Sys, vasa.webview2.WebView2 } {
                run_ui(config, assets)
            }
        }
    }
}
```

## Related Projects

- [`untacorp/blood-bindgen`](https://github.com/untacorp/blood-bindgen) — Pure Blood C-to-Blood FFI generator and strict ABI auditor used to verify `pkg/webkit/sys.blood`, `pkg/wkwebview/sys.blood`, and `pkg/webview2/sys.blood`.
