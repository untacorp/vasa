# `hello_vasa` Example

Interactive desktop WebView app written in pure Blood + HTML/CSS/JS using `vasa.core` and `vasa.webkit` (`WebKit2GTK 4.1` + `GTK 3`) with **zero `std.Unsafe`**.

## Verify (Headless) & Run (Desktop)

From the repository root:

```sh
blood check
blood lint
blood test
blood run hello_vasa.main   # Requires X11 or Wayland display
```
