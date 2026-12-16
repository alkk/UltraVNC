---
worth: yes
where: winvnc/winvnc/PropertiesDialog.cpp
added: 2026-12-16
---
# Manual RFB port accepts values outside 1..65535

`PropertiesDialog::onTabsAPPLY` saves the Manual port when `GetDlgItemInt(..., IDC_PORTRFB, &ok, TRUE)` succeeds, without a range check. 70000 is saved as `PortNumber=70000`, and `VSocket::Bind4` passes it through `htons`, which truncates it to 4464; 0 asks for an ephemeral port. The saved setting and the real listening port then disagree, also after a restart.

Same before the repo cleanup. A fix rejects anything but 1..65535 before touching the server or the setting.
