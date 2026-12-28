#pragma once

#include <string_view>

namespace ns::platform {

// Shows a window with an error and waits until it is closed. The text is UTF-8.
void showError(std::string_view title, std::string_view text);

// The release build has no console of its own. Started from one, it writes there.
void attachConsole();

} // namespace ns::platform
