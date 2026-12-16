---
worth: yes
where: winvnc/winvnc/RulesListView.cpp isValidIPAddress, winvnc/winvnc/HostRules.h
added: 2026-12-16
---
# The rule editor accepts a.b.c. templates that never match

The edit dialog lists `a.b.c.` as a valid template, and `isValidIPAddress` accepts `10.1.2.` because `strtok_s` drops the trailing delimiter. The editor stores the dot, and `host_rules::Match` then needs a `.` right after the stored prefix, so `10.1.2.3` does not match `+10.1.2.`. The validator also accepts empty interior components (`10..1`) and more than four components. Pre-existing; carried into the settings app. The issue tracker was not reachable when this was found, so it is recorded here.
