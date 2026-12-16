---
worth: yes
where: winvnc/winvnc/PropertiesDialog.cpp
added: 2026-12-16
---
# Toggling Secure in Properties does not save the re-encrypted passwords

When the "save password secure" checkbox changes, the Properties apply path decrypts both password records with the old key and re-encrypts them with the new one, but only in memory (`settings->setPasswd(crypt)` next to `Secure_old`). `SettingsManager::save()` writes the new `[admin] Secure` flag and never writes `passwd`/`passwd2`, so after a reload or a worker restart the old records are decrypted with the wrong key and both passwords stop working. Fix: call `savePassword()`/`saveViewOnlyPassword()` after the conversion. Upstream bug, found by the revmux review of the rebrand.
