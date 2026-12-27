# Retained third-party notices

These notices apply to their named components, not automatically to the entire
game. See [CREDITS.md](../CREDITS.md) and [LICENSE_AUDIT.md](../LICENSE_AUDIT.md).

- `snes-homebrew-MIT.txt`: exact copy of the parent repository license.
- `llvm-mos-sdk-LICENSE.txt`: exact copy from the inspected SDK source checkout.
- `ft2-clone-BSD-3-Clause.txt`: exact copy of the FT2 notice, retained for runtime table/automation
  provenance and the extracted reference tests.
- `game-music-emu-LGPL-2.1.txt`: exact copy from the pinned renderer vendor cache;
  the source headers specify LGPL 2.1 or later.
- `BRRtools-permission.txt`: source, credit and informal permission evidence
  for the Gaussian-compensation coefficients.
- `vbcc-toolchain-legal.txt`: legal sections extracted from the installed
  vbcc/vasm/vlink manuals, including the distinct vclib terms.
- `audit-inventory.json`: source/notice hashes, all research package names,
  asset/reference hash verification, and current ROM fingerprints.

- `credits-audit.json`: current source/component coverage, hash checks and
  verified FT2 runtime-table inclusion, produced by `scripts/audit_credits.py`.

Existing asset grants and source-page snapshots remain with `assets/cc0/` and
`research/audio/sources/` in the source workspace. Player archives include their
manifests and these notices; they do not bundle the original research assets.
Full license text does not replace the relevant
copyright headers or binary source/relinking obligations. Retired prototype material is excluded; see [INDEPENDENCE.md](../INDEPENDENCE.md).
