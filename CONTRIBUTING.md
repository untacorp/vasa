# Contributing to `vasa`

1. Ensure Blood `0.0.25`, `clang`, and `libwebkit2gtk-4.1-dev` / `libgtk-3-dev` are installed on Linux.
2. Run the full verification suite after making changes (covers `pkg/core`, `pkg/webkit`, `app/vasa`, and `examples/hello_vasa`):
   ```sh
   blood check
   blood lint
   blood test
   blood build vasa.cli.main -o ./vasa
   blood build hello_vasa.main -o ./hello_vasa
   ```
3. Audit `pkg/webkit/sys.blood` whenever C FFI declarations change:
   ```sh
   blood-bindgen check /usr/include/webkitgtk-4.1/webkit2/webkit2.h pkg/webkit/sys.blood --pkg-config webkit2gtk-4.1 --strict
   ```
4. Keep `pkg/core` strictly pure (`caps: []`). All changes must pass with `0 lint findings`.
