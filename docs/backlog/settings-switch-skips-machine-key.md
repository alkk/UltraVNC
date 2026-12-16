---
worth: yes
where: winvnc/winvnc/winvnc.cpp
added: 2026-12-16
---
# -settings opens Properties without the machine key

The `-settings` branch of `WinMain` opens the Properties dialog without `Myinit`, so `vncSetMachineKey` never runs. With `[admin] Secure=1` the dialog encrypts a new password with the default `dynkey` from `vncauth.c`, while the service worker and `-setpasswd` use the machine-derived key, so the worker cannot use a password set this way. Fix: call `vncSetMachineKey()` on that path before the dialog opens. Upstream bug, found by the revmux review of the rebrand.
