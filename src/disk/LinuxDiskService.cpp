#include "PlatformDiskService.hpp"
#include "OperationValidation.hpp"
#include "VolumeLookup.hpp"

#include <mntent.h>
#include <sys/statvfs.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace spacee::disk {
namespace {

bool equalsAny(std::string_view value, std::initializer_list<std::string_view> candidates)
{
    return std::find(candidates.begin(), candidates.end(), value) != candidates.end();
}

bool startsWith(std::string_view value, std::string_view prefix)
{
    return value.size() >= prefix.size() && value.substr(0, prefix.size()) == prefix;
}

bool isPseudoFileSystem(std::string_view fileSystem)
{
    static constexpr std::array<std::string_view, 16> pseudoFileSystems = {
        "autofs",
        "bpf",
        "cgroup",
        "cgroup2",
        "configfs",
        "debugfs",
        "devpts",
        "devtmpfs",
        "fusectl",
        "hugetlbfs",
        "mqueue",
        "proc",
        "pstore",
        "securityfs",
        "sysfs",
        "tracefs",
    };

    return std::find(pseudoFileSystems.begin(), pseudoFileSystems.end(), fileSystem)
        != pseudoFileSystems.end();
}

VolumeKind classifyVolume(std::string_view fileSystem, std::string_view device)
{
    if (equalsAny(fileSystem, {"nfs", "nfs4", "cifs", "smb3", "sshfs", "fuse.sshfs"})) {
        return VolumeKind::Network;
    }

    if (equalsAny(fileSystem, {"tmpfs", "ramfs"})) {
        return VolumeKind::RamDisk;
    }

    if (equalsAny(fileSystem, {"iso9660", "udf"}) || startsWith(device, "/dev/sr")
        || startsWith(device, "/dev/cdrom")) {
        return VolumeKind::Optical;
    }

    if (startsWith(device, "/dev/")) {
        return VolumeKind::Fixed;
    }

    return VolumeKind::Unknown;
}

DiskSpace readDiskSpace(const struct statvfs& stats)
{
    const auto fragmentSize = static_cast<std::uintmax_t>(stats.f_frsize);

    DiskSpace space;
    space.totalBytes = static_cast<std::uintmax_t>(stats.f_blocks) * fragmentSize;
    space.freeBytes = static_cast<std::uintmax_t>(stats.f_bfree) * fragmentSize;
    space.availableBytes = static_cast<std::uintmax_t>(stats.f_bavail) * fragmentSize;
    return space;
}

class MountTable {
public:
    MountTable()
        : file_(setmntent("/proc/self/mounts", "r"))
    {
        if (file_ == nullptr) {
            file_ = setmntent("/etc/mtab", "r");
        }
    }

    ~MountTable()
    {
        if (file_ != nullptr) {
            endmntent(file_);
        }
    }

    FILE* get() const
    {
        return file_;
    }

private:
    FILE* file_ = nullptr;
};

class LinuxDiskService final : public IDiskService {
public:
    std::vector<DiskVolume> listVolumes() const override
    {
        MountTable table;
        if (table.get() == nullptr) {
            return {};
        }

        std::vector<DiskVolume> volumes;
        while (const auto* entry = getmntent(table.get())) {
            const std::string device = entry->mnt_fsname != nullptr ? entry->mnt_fsname : "";
            const std::string mountPath = entry->mnt_dir != nullptr ? entry->mnt_dir : "";
            const std::string fileSystem = entry->mnt_type != nullptr ? entry->mnt_type : "";

            if (mountPath.empty() || isPseudoFileSystem(fileSystem)) {
                continue;
            }

            struct statvfs stats {
            };
            if (statvfs(mountPath.c_str(), &stats) != 0) {
                continue;
            }

            DiskVolume volume;
            volume.id = device.empty() ? mountPath : device;
            volume.label = mountPath;
            volume.mountPath = mountPath;
            volume.fileSystem = fileSystem;
            volume.fileSystemInfo = detail::makeObservedFileSystemInfo(fileSystem);
            volume.kind = classifyVolume(fileSystem, device);
            volume.space = readDiskSpace(stats);
            volume.readOnly = (stats.f_flag & ST_RDONLY) != 0;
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
            disk.info.interfaceName = "Linux block device";
            disk.info.kind = volume.kind == VolumeKind::Removable ? PhysicalDiskKind::USB
                : volume.kind == VolumeKind::RamDisk          ? PhysicalDiskKind::VirtualDisk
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
            partition.role = PartitionRole::Data;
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
        capabilities.platformName = "linux";
        capabilities.requiresElevationForMutations = true;
        capabilities.canDetectSystemPartitions = true;
        capabilities.canDetectEncryption = true;
        capabilities.canReadSmart = false;
        capabilities.fileSystems = detail::commonLinuxFileSystems();
        capabilities.operations = {
            detail::makeOperationCapability(DiskOperationKind::CreatePartition, OperationSupport::RequiresExternalTool, "Requires parted/libparted integration."),
            detail::makeOperationCapability(DiskOperationKind::DeletePartition, OperationSupport::RequiresExternalTool, "Requires parted/libparted integration."),
            detail::makeOperationCapability(DiskOperationKind::FormatPartition, OperationSupport::RequiresExternalTool, "Requires mkfs integration."),
            detail::makeOperationCapability(DiskOperationKind::CheckFileSystem, OperationSupport::RequiresExternalTool, "Requires fsck integration."),
            detail::makeOperationCapability(DiskOperationKind::CheckBadSectors, OperationSupport::RequiresExternalTool, "Requires badblocks/smartctl integration."),
            detail::makeOperationCapability(DiskOperationKind::WorkWithRaidLvmDynamicDisk, OperationSupport::RequiresExternalTool, "Requires LVM/RAID probing engine."),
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
    return std::make_unique<LinuxDiskService>();
}

} // namespace detail
} // namespace spacee::disk
