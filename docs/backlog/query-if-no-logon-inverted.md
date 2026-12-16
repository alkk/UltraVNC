---
worth: yes
where: winvnc/winvnc/PropertiesDialog.cpp collectTab, DlgInitDialog
added: 2026-12-16
---
# The no-logon query checkbox stores the inverse of what it shows

Checking "Show messagebox when no user is logged or screen is locked" (`IDC_QNOLOGON`) stores `QueryIfNoLogon=0`: `collectTab` writes `!BM_GETCHECK`, and `DlgInitDialog` shows `!getQueryIfNoLogon()`. `vncClient` (vncclient.cpp:1112 and 1116) skips the accept dialog when no user is logged on, and rejects or accepts without asking when the workstation is locked, exactly when `QueryIfNoLogon` is 0. So the admin gets the opposite of what the checkbox says. Pre-existing; carried into the settings app. The issue tracker was not reachable when this was found, so it is recorded here.
