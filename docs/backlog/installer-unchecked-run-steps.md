---
worth: maybe
where: installer/nxvnc.iss [Run], winvnc/winvnc/winvnc.cpp WinMain -install branch
added: 2026-12-16
---
# Setup ignores helper and service-start failures

The `[Run]` entries for `-softwarecad`, `-setpasswd` and `-install` run without a check on the exit code. When one of them fails, setup still reports success. For example, if the password write fails or the service does not start, the kiosk is left without a password or without a running server, and the setup log shows no error. The `-install` branch in `WinMain` also discards the results of service registration and start.

To fix it, run these steps from `[Code]` with `Exec(..., ewWaitUntilTerminated, ResultCode)`. Do not log the password argument (`RunHidden` logs its parameters). Make setup fail when a step fails or when the service is not running at the end. Make `-install` return a non-zero code when registration or start fails.

Codex found this in its design review of the rebrand. The user chose to keep it out of the rebrand.
