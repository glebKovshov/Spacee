#pragma once

#include "spacee/ui/IUiHost.hpp"

#include <memory>

namespace spacee::ui::detail {

std::unique_ptr<IUiHost> createQtUiHost();

} // namespace spacee::ui::detail
