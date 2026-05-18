#pragma once

#include "spacee/ui/IUiHost.hpp"

#include <memory>

namespace spacee::ui {

std::unique_ptr<IUiHost> createUiHost();

} // namespace spacee::ui
