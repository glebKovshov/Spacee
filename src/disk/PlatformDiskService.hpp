#pragma once

#include "spacee/disk/IDiskService.hpp"

#include <memory>

namespace spacee::disk::detail {

std::unique_ptr<IDiskService> createPlatformDiskService();

} // namespace spacee::disk::detail
