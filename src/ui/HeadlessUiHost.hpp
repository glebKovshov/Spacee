#pragma once

#include "spacee/ui/IUiHost.hpp"

#include <memory>

namespace spacee::ui::detail {

std::unique_ptr<IUiHost> createHeadlessUiHost();

} // namespace spacee::ui::detail
