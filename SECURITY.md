# Security Policy

## Scope

Please report security-sensitive vulnerabilities privately, including:

- IPC command capability bypasses (`CapabilityPolicy`) allowing unauthorized frontend commands to execute.
- JavaScript bridge injection or escaping bugs in `window.__vasa._resolve(...)`.
- Path traversal bypasses in virtual asset path resolution (`sanitize_asset_path`).
- Memory safety or pointer-lifetime issues across the C GTK / WebKit2GTK FFI boundary ([`pkg/webkit`](pkg/webkit/sys.blood)).

## Reporting a Vulnerability

**Do not open a public GitHub issue for security bugs.**

Report vulnerabilities privately through GitHub **Security -> Advisories -> Report a vulnerability** on `untacorp/vasa`.
