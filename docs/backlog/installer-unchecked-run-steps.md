---
worth: maybe
where: installer/nxvnc.iss [Run], winvnc/winvnc/winvnc.cpp WinMain -install branch
added: 2026-12-16
---
# Setup ignores helper and service-start failures

The `[Run]` entries for `-softwarecad` and `-install` run without a check on the exit code. Setup can report success when the service fails to start. The `-install` branch in `WinMain` also discards the results of service registration and start.

To fix it, run these steps from `[Code]` with `Exec(..., ewWaitUntilTerminated, ResultCode)`. Make setup fail when a step fails or when the service is not running at the end. Make `-install` return a non-zero code when registration or start fails.

Codex found this in its design review of the rebrand. The user chose to keep it out of the rebrand.
