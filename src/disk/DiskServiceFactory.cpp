#include "spacee/disk/DiskServiceFactory.hpp"

#include "PlatformDiskService.hpp"

namespace spacee::disk {

std::unique_ptr<IDiskService> createDiskService()
{
    return detail::createPlatformDiskService();
}

const char* platformName() noexcept
{
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#elif defined(__linux__)
    return "linux";
#else
    return "unsupported";
#endif
}

} // namespace spacee::disk
