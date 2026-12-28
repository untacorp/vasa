# Contributing to `vasa`

1. Ensure Blood `0.0.25` and `clang` are installed.
2. Run the full verification suite after making changes:
   ```sh
   blood check
   blood lint
   blood test
   blood build vasa.cli.main -o ./vasa
   ```
3. Keep `pkg/schema`, `pkg/diff`, and `pkg/codegen` strictly pure (`caps: []`). Isolate filesystem/CLI logic in `app/vasa`.
4. All changes must pass with `0` lint findings (`blood lint`).
