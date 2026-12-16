// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string_view>

namespace host_rules {

enum class Result { Accept, Query, Reject };

// AuthHosts is a colon-separated list of signed address prefixes. The last
// matching rule wins. Only an entirely empty list gets the query default.
inline Result Match(std::string_view host, std::string_view rules, unsigned querySetting, bool inGrace)
{
	Result result = rules.empty() && querySetting == 4 ? Result::Query : Result::Accept;
	while (!rules.empty()) {
		// Consume the sign first, even if malformed. In particular a leading
		// ':' consumes that position and skips through the next delimiter.
		const char sign = rules.front();
		rules.remove_prefix(1);
		const auto end = rules.find(':');
		const auto prefix = rules.substr(0, end);
		if (prefix.empty() || host == prefix ||
			(host.size() > prefix.size() && host[prefix.size()] == '.' &&
			 host.substr(0, prefix.size()) == prefix)) {
			switch (sign) {
			case '+': result = Result::Accept; break;
			case '-': result = Result::Reject; break;
			case '?': result = Result::Query; break;
			}
		}
		if (end == std::string_view::npos)
			break;
		rules.remove_prefix(end + 1);
	}

	if (result != Result::Query)
		return result;
	if (querySetting == 2)
		return Result::Reject;
	return inGrace ? Result::Accept : Result::Query;
}

} // namespace host_rules
