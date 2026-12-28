# `vasa` Architecture & Design Invariants

`vasa` follows a strict pure-core / edge-effects split for Blood `0.0.25`:

1. **`vasa.schema` (`pkg/schema`, `caps: []`)**
   - Owns canonical data types (`Schema`, `Model`, `Column`, `ForeignKey`, `Index`, `ColumnType`, `ReferentialAction`, `Dialect`).
   - Enforces structural invariants via `Schema.validate()` before diffing or codegen runs:
     - No duplicate model or column names
     - Every model defines a primary key column
     - Foreign key targets resolve to existing models and columns
     - `ON DELETE SET NULL` is rejected on non-nullable columns
     - Index columns exist on their parent model
2. **`vasa.diff` (`pkg/diff`, `caps: []`)**
   - Deterministic structural diff between two validated `Schema` snapshots (`old` -> `new`).
   - Emits ordered `MigrationStep` items plus explicit `Warning` diagnostics (`DestructiveDropTable`, `DestructiveDropColumn`, `RequiredColumnWithoutDefault`, `ColumnTypeChanged`).
   - Renders dialect-accurate SQL DDL (`Sqlite` and `Postgres`) with proper identifier quoting.
3. **`vasa.codegen` (`pkg/codegen`, `caps: []`)**
   - Translates validated `Schema` models and optional `Plan` SQL into Blood `0.0.25` declarations targeting `pkg/sql` (`@derive(sql.Row, sql.Table, sql.Patch)`, `@sql.Table(...)` attributes, column constants, and `sql.Migration` values).
4. **`vasa` CLI (`app/vasa`, `caps: [.Env, .Fs, .Stdio]`)**
   - Parses CLI arguments via `std.cli`, reads `.vasa` schema files from disk, and formats diagnostics or generated outputs cleanly.
