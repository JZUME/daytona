# Wayland protocol definitions

Protocol XML files Daytona generates client code from, copied unchanged.
Each keeps its own copyright and licence notice.

| File | Source | Licence |
|---|---|---|
| `wlr-foreign-toplevel-management-unstable-v1.xml` | wlr-protocols, as shipped in wlroots 0.18.2 (Debian 13 source package `wlroots`) | Permissive (HPND-style notice in the file); GPL-compatible |
| `wlr-output-management-unstable-v1.xml` | wlr-protocols, as shipped in wlroots 0.18.2 (Debian 13 source package `wlroots`) | Permissive (HPND-style notice in the file); GPL-compatible |
| `virtual-keyboard-unstable-v1.xml` | wlroots 0.18.2's `protocol/` directory (Debian 13 source package `wlroots`); used by a smoke test helper only | MIT (notice in the file); GPL-compatible |
| `wlr-virtual-pointer-unstable-v1.xml` | wlr-protocols, as shipped in wlroots 0.18.2 (Debian 13 source package `wlroots`); used by a smoke test helper only | MIT (notice in the file); GPL-compatible |

Debian 13 does not package wlr-protocols (nor the virtual keyboard protocol), so the files are kept here.
