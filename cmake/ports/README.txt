Overlay ports, read only by the macos preset (CMakePresets.json, VCPKG_OVERLAY_PORTS).

sdl3-shadercross: vcpkg's port at 3.0.0-preview2 port-version 1 (microsoft/vcpkg,
git tree 4ed646362eee327de89f621cb23d6ac76bf40e82), which builds shadercross without
DirectX's shader compiler on macOS. Our builtin-baseline has port-version 0, which
doesn't build there. A manifest override would need the newer version database on
every machine, which the Windows runner's preinstalled vcpkg lacks, so the port is
copied here instead (docs/adr/0007). Remove it once the baseline moves past it.
