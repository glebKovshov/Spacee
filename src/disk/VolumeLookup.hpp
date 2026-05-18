#pragma once

#include "spacee/disk/DiskTypes.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace spacee::disk::detail {

inline std::string normalizedPath(std::string_view path)
{
    std::string value(path.begin(), path.end());
    std::replace(value.begin(), value.end(), '\\', '/');

    while (value.size() > 1 && value.back() == '/') {
        value.pop_back();
    }

#if defined(_WIN32)
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
#endif

    return value;
}

inline std::optional<DiskVolume> findVolumeByMountPath(
    const std::vector<DiskVolume>& volumes,
    std::string_view mountPath)
{
    const std::string needle = normalizedPath(mountPath);

    for (const auto& volume : volumes) {
        if (normalizedPath(volume.mountPath) == needle || normalizedPath(volume.id) == needle) {
            return volume;
        }
    }

    return std::nullopt;
}

} // namespace spacee::disk::detail
