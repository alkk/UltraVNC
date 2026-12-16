// SPDX-License-Identifier: GPL-3.0-or-later

#include "HostRules.h"
#include <cstdio>

using host_rules::Result;

int main()
{
	const struct {
		const char* host;
		const char* rules;
		unsigned querySetting;
		bool inGrace;
		Result expected;
	} cases[] = {
		{ "10.1", "-:+10", 2, false, Result::Accept },
		{ "10.1", "+10:-", 2, false, Result::Reject },
		{ "10.1", "-10.1", 2, false, Result::Reject },
		{ "10.1.2", "-10.1", 2, false, Result::Reject },
		{ "10.10.2", "-10.1", 2, false, Result::Accept },
		{ "10.1", "-10.1.2", 2, false, Result::Accept },
		{ "10.1", "", 4, false, Result::Query },
		{ "10.1", "", 4, true, Result::Accept },
		{ "10.1", "", 2, false, Result::Accept },
		{ "10.1", "-11", 4, false, Result::Accept },
		{ "10.1", "?10", 2, false, Result::Reject },
		{ "10.1", "?10", 2, true, Result::Reject },
		{ "10.1", "?10", 4, false, Result::Query },
		{ "10.1", "?10", 4, true, Result::Accept },
		{ "10.1", "-10", 4, true, Result::Reject },
		{ "10.1", ":-10", 4, false, Result::Accept },
		{ "10.1", "-10", 4, false, Result::Reject },
		{ "10.1", "-:bad:+10", 4, false, Result::Accept },
		{ "10.1", "-10:bad", 4, false, Result::Reject },
		{ "10.1", "-10::+10", 4, false, Result::Reject },
		{ "10.1", "bad:-10:", 4, false, Result::Reject },
		{ "10.1", "?", 4, false, Result::Query },
	};
	int failures = 0;
	for (const auto& test : cases) {
		auto actual = host_rules::Match(test.host, test.rules, test.querySetting, test.inGrace);
		if (actual != test.expected) {
			std::fprintf(stderr, "host=%s rules='%s' query=%u grace=%d expected %d, got %d\n",
				test.host, test.rules, test.querySetting, test.inGrace, int(test.expected), int(actual));
			++failures;
		}
	}
	if (failures)
		return 1;
	std::puts("host_rules_test: ok");
	return 0;
}
