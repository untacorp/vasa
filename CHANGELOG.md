# Changelog

All notable changes to `vasa` are documented in this file.

## [Unreleased]

### Added
- Initial Blood `0.0.25` workspace architecture (`pkg/schema`, `pkg/diff`, `pkg/codegen`, `app/vasa`).
- Pure `.vasa` schema DSL parser, invariant validator, SQLite/Postgres migration diff engine, and `pkg/sql` Blood code generator.
- CLI commands (`validate`, `diff`, `generate`) and CI workflow.
