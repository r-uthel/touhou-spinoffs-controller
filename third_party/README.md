# Third-party components and references

No third-party source code or binary dependency is vendored yet.

## TH075 source reconstruction

- Repository: https://github.com/N0zoM1z0/th075
- Pinned reference commit: `cb940134723f677f1f398df3e5a35a1251c9c667`
- License at that revision: MIT
- Use: research reference for TH075 v1.11 input behavior and data layouts.
- Policy: link to source files; do not copy large portions of the reconstruction into this repository without a specific need and attribution.

## Existing TH075 DirectInput proxy

- Installed binary SHA-256 is documented in [RESEARCH_FINDINGS.md](../docs/RESEARCH_FINDINGS.md).
- Source and license are currently unknown.
- Do not redistribute or replace it until source provenance, license, exports, and build behavior are established.

## Future dependencies

For every proposed dependency, record:
- Exact upstream repository and pinned commit/release.
- License and required notices.
- Static/dynamic linkage.
- Runtime files shipped.
- Whether the dependency is necessary.

Do not add SDL, HIDAPI, ViGEm, or a driver dependency by default. First test native DirectInput. A process-local HID-backed DirectInput implementation may be enough if native enumeration is inadequate.
