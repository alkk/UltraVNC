---
worth: yes
where: winvnc/winvnc/Localization.h
added: 2026-12-16
---
# Unused CAD error strings, loaded from the wrong ID

`Load_Localization` loads `ID_CADERROR` into all three buffers: `sz_ID_CADERROR`, `sz_ID_CADERRORFILE` and `sz_ID_CADPERMISSION`. This mistake comes from upstream. No code reads any of the three buffers (`grep -rn "sz_ID_CAD" winvnc --include=*.cpp` finds nothing), and two of the strings are about a `cad.exe` that the fork does not ship. Delete the buffers, their `LoadString` calls, the three string-table entries in `winvnc.rc` and their IDs in `resource.h`. Found while doing the rebrand (Task 4).
