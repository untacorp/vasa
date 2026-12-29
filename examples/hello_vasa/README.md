# `hello_vasa` Example

Interactive multi-file desktop WebView app written in pure Blood + HTML/CSS/JS using `vasa.core` (`@derive(vasa.core.Api)`, `ApiRouter`), `vasa.webkit` (`vasa://localhost/` custom protocol + `WebKit2GTK 4.1`), and generated frontend bindings from `vasa gen` with **zero `std.Unsafe`**.

## Files

- [`src/main.blood`](src/main.blood): `@derive(vasa.core.Api)` service (`HelloApi`, ops `greet` and `ping`) + `HelloApi.Live` layer served over `vasa://localhost/index.html`.
- [`src/vasa_assets.blood`](src/vasa_assets.blood): Generated embedded frontend asset table (`vasa gen`).
- [`ui/`](ui/index.html): HTML/CSS/ES module frontend consuming generated `ui/vasa_api.js` (`ui/vasa_api.d.ts` for TypeScript checking).

## Verify (Headless), Regenerate & Run (Desktop)

From the repository root:

```sh
blood check
blood lint
blood test
blood run vasa.cli.main -- gen --src examples/hello_vasa/src --ui examples/hello_vasa/ui --assets-out examples/hello_vasa/src/vasa_assets.blood --js-out examples/hello_vasa/ui/vasa_api.js --dts-out examples/hello_vasa/ui/vasa_api.d.ts
blood run hello_vasa.main   # Requires X11 or Wayland display
```
