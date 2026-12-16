// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// The [admin] Secure=1 password key, derived from this machine.
void vncSetMachineKey();

// nxvnc.exe -setpasswd [<password>|-random]: writes the full-access password
// to the INI the service reads. Returns the process exit code.
int RunSetPasswd(const char* appFolder, const char* password);
