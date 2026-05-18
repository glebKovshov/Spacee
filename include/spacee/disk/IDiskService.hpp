#pragma once

#include "spacee/disk/DiskTypes.hpp"

#include <optional>
#include <string_view>
#include <vector>

namespace spacee::disk {

class IDiskService {
public:
    virtual ~IDiskService() = default;

    virtual std::vector<DiskVolume> listVolumes() const = 0;
    virtual std::vector<PhysicalDisk> listPhysicalDisks() const = 0;
    virtual DiskServiceCapabilities capabilities() const = 0;
    virtual std::optional<DiskVolume> volumeByMountPath(std::string_view mountPath) const = 0;
    virtual OperationValidation validateOperation(const DiskOperationRequest& request) const = 0;
    virtual OperationResult executeOperation(const DiskOperationRequest& request) = 0;
};

} // namespace spacee::disk
