# `vasa`

**Pure Blood (`v0.0.25`)** declarative schema toolkit, deterministic SQL migration diff engine, and type-safe Blood code generator built on top of Blood's standard [`pkg/sql`](https://github.com/anomalyco/blood) (`sql`, `sql.sqlite`, `sql.pg`).

> [!NOTE]
> `vasa` is in early active development (`v0.1.0-dev`). Rather than re-implementing SQLite or PostgreSQL wire drivers, `vasa` complements Blood's built-in `pkg/sql` runtime by automating schema validation, SQL migration diffs, and `@derive(sql.Row, sql.Table, sql.Patch)` code generation.

## Why `vasa`?

Blood `v0.0.25` already includes fast native database drivers (`bsqlite` and `pg`), query predicates (`sql.eq`, `sql.load_many`), and checksum-verified `sql.Migration` execution — while leaving schema lifecycle tooling to application code:

- **Declarative schema IR & validation (`pkg/schema`, `caps: []`):** Models, primary keys, foreign keys with referential actions (`CASCADE`, `RESTRICT`, `SET NULL`), unique constraints, and indexes, validated before emitting SQL or Blood code.
- **Migration diff engine (`pkg/diff`, `caps: []`):** Computes deterministic forward SQL DDL diffs (`Sqlite` & `Postgres`) between schema revisions and flags destructive or non-null-without-default changes cleanly.
- **Type-safe Blood codegen (`pkg/codegen`, `caps: []`):** Emits `@derive(sql.Row, sql.Table, sql.Patch)` model structs, column/relation metadata, and `sql.Migration` constants compatible with Blood `pkg/sql`.
- **CLI (`app/vasa`):** Pure-Blood CLI (`validate`, `diff`, `generate`) with capability-isolated pure core libraries.

## Workspace Architecture

```text
vasa/
├── pkg/schema/    # Pure (caps: []) schema IR, invariants, and .vasa DSL parser
├── pkg/diff/      # Pure (caps: []) schema diff planner, safety diagnostics, SQL DDL renderer
├── pkg/codegen/   # Pure (caps: []) Blood @derive(sql.*) + sql.Migration code generator
└── app/vasa/      # CLI entrypoint (`vasa.cli.main`) orchestrating filesystem & stdio
```

See [`docs/architecture.md`](docs/architecture.md) for invariants and planned milestones.

## Schema DSL Example

```vasa
model User @table("users") {
    id: i64 @pk
    email: str @unique
    display_name: str?
}

model Post @table("posts") {
    id: i64 @pk
    author_id: i64 @fk(User.id, on_delete: cascade)
    title: str
}
```

## Build & Verify

Requires Blood **`0.0.25`** (pinned in [`workspace.blood`](workspace.blood)) and `clang`:

```sh
blood check
blood lint
blood test
blood build vasa.cli.main -o ./vasa
./vasa --version
```

### Quick CLI Usage

```sh
./vasa validate schema.vasa
./vasa diff old.vasa new.vasa --dialect sqlite
./vasa generate schema.vasa --version 1 --name init -o src/db_schema.blood
```

## License

[`LICENSE`](LICENSE) — MIT License, matching the Blood ecosystem.
