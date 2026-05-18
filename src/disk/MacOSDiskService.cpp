#include "PlatformDiskService.hpp"
#include "OperationValidation.hpp"
#include "VolumeLookup.hpp"

#include <sys/mount.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace spacee::disk {
namespace {

bool startsWith(std::string_view value, std::string_view prefix)
{
    return value.size() >= prefix.size() && value.substr(0, prefix.size()) == prefix;
}

VolumeKind classifyVolume(std::string_view fileSystem, std::string_view device, unsigned long flags)
{
    if (fileSystem == "nfs" || fileSystem == "smbfs" || fileSystem == "afpfs") {
        return VolumeKind::Network;
    }

    if (fileSystem == "cd9660" || fileSystem == "udf") {
        return VolumeKind::Optical;
    }

    if ((flags & MNT_LOCAL) == 0) {
        return VolumeKind::Network;
    }

    if (startsWith(device, "/dev/") || fileSystem == "apfs" || fileSystem == "hfs") {
        return VolumeKind::Fixed;
    }

    return VolumeKind::Unknown;
}

bool isPseudoFileSystem(std::string_view fileSystem)
{
    return fileSystem == "devfs" || fileSystem == "procfs";
}

DiskSpace readDiskSpace(const struct statfs& mount)
{
    const auto blockSize = static_cast<std::uintmax_t>(mount.f_bsize);

    DiskSpace space;
    space.totalBytes = static_cast<std::uintmax_t>(mount.f_blocks) * blockSize;
    space.freeBytes = static_cast<std::uintmax_t>(mount.f_bfree) * blockSize;
    space.availableBytes = static_cast<std::uintmax_t>(mount.f_bavail) * blockSize;
    return space;
}

class MacOSDiskService final : public IDiskService {
public:
    std::vector<DiskVolume> listVolumes() const override
    {
        struct statfs* mounts = nullptr;
        const int count = getmntinfo(&mounts, MNT_NOWAIT);
        if (count <= 0 || mounts == nullptr) {
            return {};
        }

        std::vector<DiskVolume> volumes;
        for (int index = 0; index < count; ++index) {
            const auto& mount = mounts[index];
            const std::string fileSystem = mount.f_fstypename;
            if (isPseudoFileSystem(fileSystem)) {
                continue;
            }

            const std::string mountPath = mount.f_mntonname;
            const std::string device = mount.f_mntfromname;

            DiskVolume volume;
            volume.id = device.empty() ? mountPath : device;
            volume.label = mountPath;
            volume.mountPath = mountPath;
            volume.fileSystem = fileSystem;
            volume.fileSystemInfo = detail::makeObservedFileSystemInfo(fileSystem);
            volume.kind = classifyVolume(fileSystem, device, mount.f_flags);
            volume.space = readDiskSpace(mount);
            volume.readOnly = (mount.f_flags & MNT_RDONLY) != 0;
            volumes.push_back(volume);
        }

        std::sort(volumes.begin(), volumes.end(), [](const DiskVolume& left, const DiskVolume& right) {
            return left.mountPath < right.mountPath;
        });

        return volumes;
    }

    std::vector<PhysicalDisk> listPhysicalDisks() const override
    {
        const auto volumes = listVolumes();
        std::vector<PhysicalDisk> disks;
        disks.reserve(volumes.size());

        for (const auto& volume : volumes) {
            PhysicalDisk disk;
            disk.info.id = volume.id;
            disk.info.displayName = volume.id.empty() ? volume.mountPath : volume.id;
            disk.info.devicePath = volume.id;
            disk.info.interfaceName = "macOS storage device";
            disk.info.kind = volume.kind == VolumeKind::Network ? PhysicalDiskKind::VirtualDisk
                                                                : PhysicalDiskKind::Unknown;
            disk.info.partitionTable = PartitionTableKind::Unknown;
            disk.info.sizeBytes = static_cast<std::uint64_t>(volume.space.totalBytes);
            disk.info.readOnly = volume.readOnly;
            disk.info.smart.health = SmartHealth::Unknown;
            disk.info.smart.summary = "SMART probing is not wired to this backend yet.";

            PartitionInfo partition;
            partition.id = volume.mountPath;
            partition.diskId = disk.info.id;
            partition.displayName = volume.label;
            partition.label = volume.label;
            partition.mountPath = volume.mountPath;
            partition.fileSystem = volume.fileSystem;
            partition.fileSystemInfo = volume.fileSystemInfo;
            partition.role = volume.fileSystem == "apfs" ? PartitionRole::APFS
                : volume.fileSystem == "hfs"             ? PartitionRole::HFS
                                                         : PartitionRole::Data;
            partition.status = volume.readOnly ? PartitionStatus::ReadOnly : PartitionStatus::Healthy;
            partition.range.sizeBytes = static_cast<std::uint64_t>(volume.space.totalBytes);
            partition.availableBytes = static_cast<std::uint64_t>(volume.space.availableBytes);
            partition.freeBytes = static_cast<std::uint64_t>(volume.space.freeBytes);
            partition.readOnly = volume.readOnly;
            disk.partitions.push_back(partition);
            disks.push_back(disk);
        }

        return disks;
    }

    DiskServiceCapabilities capabilities() const override
    {
        DiskServiceCapabilities capabilities;
        capabilities.platformName = "macos";
        capabilities.requiresElevationForMutations = true;
        capabilities.canDetectSystemPartitions = true;
        capabilities.canDetectEncryption = true;
        capabilities.canReadSmart = false;
        capabilities.fileSystems = detail::commonMacOSFileSystems();
        capabilities.operations = {
            detail::makeOperationCapability(DiskOperationKind::CreatePartition, OperationSupport::RequiresExternalTool, "Requires diskutil integration."),
            detail::makeOperationCapability(DiskOperationKind::DeletePartition, OperationSupport::RequiresExternalTool, "Requires diskutil integration."),
            detail::makeOperationCapability(DiskOperationKind::FormatPartition, OperationSupport::RequiresExternalTool, "Requires diskutil integration."),
            detail::makeOperationCapability(DiskOperationKind::ResizePartition, OperationSupport::RequiresExternalTool, "Requires diskutil/APFS container integration."),
            detail::makeOperationCapability(DiskOperationKind::CheckFileSystem, OperationSupport::RequiresExternalTool, "Requires diskutil verify/repair integration."),
        };
        return capabilities;
    }

    std::optional<DiskVolume> volumeByMountPath(std::string_view mountPath) const override
    {
        return detail::findVolumeByMountPath(listVolumes(), mountPath);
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
    return std::make_unique<MacOSDiskService>();
}

} // namespace detail
} // namespace spacee::disk
