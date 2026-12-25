# Tests and validation

No executable tests exist yet because the existing proxy source/build project has not been supplied.

Planned validation layers:

1. **Build validation:** reproduce the current proxy's x86 exports and dependencies before modifications.
2. **COM contract tests:** QueryInterface, reference counts, method forwarding, and device lifetime.
3. **DirectInput diagnostics:** enumerate, create, set format, set cooperative level, acquire, poll, and read DIJOYSTATE.
4. **State decoding:** validate left stick, right stick (if used), D-pad/POV, triggers, face buttons, shoulders, Options, and simultaneous inputs.
5. **Game regression:** keyboard still works; game starts; rescaler works; focus transitions recover; unplug/reconnect does not leave stuck state.
6. **Rollback:** restore original proxy and verify its recorded SHA-256 exactly.

Tests must report the operation, HRESULT, expected result, actual result, and device identity without printing unique hardware instance paths.
