---
worth: maybe
where: winvnc/winvnc/UltraVNCService.cpp
added: 2026-12-16
---
# Forced worker kill events show "description cannot be found"

`reportWorkerError` writes to the Application log with `RegisterEventSource(NULL, "nxvnc")` and event ID 1, but nothing registers `HKLM\SYSTEM\CurrentControlSet\Services\EventLog\Application\nxvnc` with an `EventMessageFile`. Event Viewer shows "The description for Event ID 1 from source nxvnc cannot be found" before the inserted text, which looks like a broken install to an admin investigating a stuck worker.

A fix adds a message table resource (one `%1` message) to `nxvnc.exe`, registers the source in `install_service` and removes it in `uninstall_service`. Found by the revmux review of the settings app branch.
