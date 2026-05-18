#include "PlatformDiskService.hpp"
#include "OperationValidation.hpp"

#include <string_view>
#include <vector>

namespace spacee::disk {
namespace {

class UnsupportedDiskService final : public IDiskService {
public:
    std::vector<DiskVolume> listVolumes() const override
    {
        return {};
    }

    std::vector<PhysicalDisk> listPhysicalDisks() const override
    {
        return {};
    }

    DiskServiceCapabilities capabilities() const override
    {
        DiskServiceCapabilities capabilities;
        capabilities.platformName = "unsupported";
        capabilities.requiresElevationForMutations = true;
        return capabilities;
    }

    std::optional<DiskVolume> volumeByMountPath(std::string_view) const override
    {
        return std::nullopt;
    }

    OperationValidation validateOperation(const DiskOperationRequest& request) const override
    {
        return detail::makeUnsupportedValidation(request);
    }

    OperationResult executeOperation(const DiskOperationRequest& request) override
    {
        return detail::makeUnsupportedResult(request);
    }
};

} // namespace

namespace detail {

std::unique_ptr<IDiskService> createPlatformDiskService()
{
    return std::make_unique<UnsupportedDiskService>();
}

} // namespace detail
} // namespace spacee::disk
