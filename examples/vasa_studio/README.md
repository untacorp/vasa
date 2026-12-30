# Vasa Studio (`vasa_studio`)

Multi-window native desktop showcase for **`vasa` (`0.1.0`)**, demonstrating:

- **Two synchronized native windows** (`AppLoop.open_api_window` + `AppLoop.next_event`):
  - **Main Workspace** (`vasa://localhost/index.html`) — Document editor with live character/word/line metrics, native file dialogs (`open_file`, `save_file`, `open_folder`), OS clipboard sync (`clipboard_read_text`, `clipboard_write_text`), OS app directory discovery (`app_data_dir`, `app_config_dir`), native window controls (`center`, `minimize`, `maximize`, `unmaximize`, `set_always_on_top`), and origin-gated navigation demo links (`OpenExternal` vs `Deny`).
  - **Telemetry Inspector** (`vasa://localhost/inspector.html`) — Real-time multi-window event monitor toggled dynamically from the workspace.
- **Typed Events (`@derive(std.Json, vasa.core.Event)`)** + **`vasa gen` TypeScript/JS Wrappers**:
  - `WorkspaceStateEvent` and `TelemetryLogEvent` compiled with `@derive(vasa.core.Event)` and pushed via `AppLoop.broadcast_json(...)` to generated `onWorkspaceStateEvent(...)` / `onTelemetryLogEvent(...)` subscribers in `ui/vasa_api.js` and `ui/vasa_api.d.ts`.

## Regenerate UI Bindings & Embedded Assets

```sh
vasa gen --src examples/vasa_studio/src --ui examples/vasa_studio/ui
```

## Check, Test & Run

```sh
blood check vasa_studio
blood lint vasa_studio
blood test vasa_studio
blood run vasa_studio
```
