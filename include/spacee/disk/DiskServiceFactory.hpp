#pragma once

#include "spacee/disk/IDiskService.hpp"

#include <memory>

namespace spacee::disk {

std::unique_ptr<IDiskService> createDiskService();
const char* platformName() noexcept;

} // namespace spacee::disk
