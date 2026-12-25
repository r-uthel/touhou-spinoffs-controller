# Source tree

No implementation source is committed yet.

Planned modules are described in [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md). The existing TH075 DirectInput proxy must be collected and rebuilt before adding new source files. Do not create a second unrelated `dinput8.dll` implementation that conflicts with the installed proxy.

The first code change should be a low-overhead diagnostic extension to the existing proxy, not a speculative HID backend.
