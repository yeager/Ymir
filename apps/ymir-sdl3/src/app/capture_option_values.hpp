#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace app {

// Collect every occurrence in argument order, including comma-separated values.
// Read the parser's sequential arguments, which retain every occurrence.
template <typename Arguments>
std::vector<std::string> CaptureOptionValues(const Arguments &arguments,
                                             std::string_view option) {
    std::vector<std::string> values;
    for (const auto &argument : arguments) {
        if (argument.key() != option) continue;
        std::string_view value = argument.value();
        for (;;) {
            const auto comma = value.find(',');
            values.emplace_back(value.substr(0, comma));
            if (comma == std::string_view::npos) break;
            value.remove_prefix(comma + 1);
        }
    }
    return values;
}

} // namespace app
