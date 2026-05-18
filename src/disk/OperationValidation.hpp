#pragma once

#include "spacee/disk/DiskTypes.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace spacee::disk::detail {

inline const char* operationName(DiskOperationKind kind)
{
    switch (kind) {
    case DiskOperationKind::CreatePartition:
        return "Create partition";
    case DiskOperationKind::DeletePartition:
        return "Delete partition";
    case DiskOperationKind::FormatPartition:
        return "Format partition";
    case DiskOperationKind::ChangeDriveLetter:
        return "Change drive letter";
    case DiskOperationKind::RenameVolume:
        return "Rename volume";
    case DiskOperationKind::ResizePartition:
        return "Resize partition";
    case DiskOperationKind::ExtendPartition:
        return "Extend partition";
    case DiskOperationKind::ShrinkPartition:
        return "Shrink partition";
    case DiskOperationKind::MovePartition:
        return "Move partition";
    case DiskOperationKind::MergePartitions:
        return "Merge partitions";
    case DiskOperationKind::SplitPartition:
        return "Split partition";
    case DiskOperationKind::ClonePartition:
        return "Clone partition";
    case DiskOperationKind::ConvertPartitionTable:
        return "Convert MBR/GPT";
    case DiskOperationKind::SetActivePartition:
        return "Set active/boot partition";
    case DiskOperationKind::CheckFileSystem:
        return "Check file system";
    case DiskOperationKind::BackupPartitionTable:
        return "Backup partition table";
    case DiskOperationKind::CloneDisk:
        return "Clone disk";
    case DiskOperationKind::MigrateOperatingSystem:
        return "Migrate operating system";
    case DiskOperationKind::CreateBootableUsb:
        return "Create bootable USB";
    case DiskOperationKind::RecoverDeletedPartitions:
        return "Recover deleted partitions";
    case DiskOperationKind::WorkWithRaidLvmDynamicDisk:
        return "RAID/LVM/dynamic disk operation";
    case DiskOperationKind::SecureEraseDisk:
        return "Secure erase disk";
    case DiskOperationKind::ConvertFileSystem:
        return "Convert file system";
    case DiskOperationKind::AttachVirtualDisk:
        return "Attach virtual disk";
    case DiskOperationKind::DetachVirtualDisk:
        return "Detach virtual disk";
    case DiskOperationKind::CheckBadSectors:
        return "Check bad sectors";
    }

    return "Disk operation";
}

inline OperationRisk operationRisk(DiskOperationKind kind)
{
    switch (kind) {
    case DiskOperationKind::CheckFileSystem:
    case DiskOperationKind::BackupPartitionTable:
    case DiskOperationKind::CheckBadSectors:
    case DiskOperationKind::AttachVirtualDisk:
    case DiskOperationKind::DetachVirtualDisk:
        return OperationRisk::ReadOnly;
    case DiskOperationKind::ChangeDriveLetter:
    case DiskOperationKind::RenameVolume:
    case DiskOperationKind::ShrinkPartition:
    case DiskOperationKind::ExtendPartition:
    case DiskOperationKind::ResizePartition:
        return OperationRisk::Low;
    case DiskOperationKind::DeletePartition:
    case DiskOperationKind::FormatPartition:
    case DiskOperationKind::CreatePartition:
    case DiskOperationKind::MovePartition:
    case DiskOperationKind::MergePartitions:
    case DiskOperationKind::SplitPartition:
    case DiskOperationKind::ClonePartition:
    case DiskOperationKind::ConvertPartitionTable:
    case DiskOperationKind::SetActivePartition:
    case DiskOperationKind::CloneDisk:
    case DiskOperationKind::MigrateOperatingSystem:
    case DiskOperationKind::CreateBootableUsb:
    case DiskOperationKind::RecoverDeletedPartitions:
    case DiskOperationKind::WorkWithRaidLvmDynamicDisk:
    case DiskOperationKind::ConvertFileSystem:
        return OperationRisk::Destructive;
    case DiskOperationKind::SecureEraseDisk:
        return OperationRisk::Critical;
    }

    return OperationRisk::Destructive;
}

inline bool equalsIgnoreCase(std::string_view left, std::string_view right)
{
    if (left.size() != right.size()) {
        return false;
    }

    for (std::size_t index = 0; index < left.size(); ++index) {
        const auto leftChar = left[index] >= 'A' && left[index] <= 'Z' ? left[index] - 'A' + 'a' : left[index];
        const auto rightChar = right[index] >= 'A' && right[index] <= 'Z' ? right[index] - 'A' + 'a' : right[index];
        if (leftChar != rightChar) {
            return false;
        }
    }

    return true;
}

inline FileSystemKind fileSystemKindFromName(std::string_view name)
{
    if (name.empty()) {
        return FileSystemKind::None;
    }
    if (equalsIgnoreCase(name, "ntfs")) {
        return FileSystemKind::NTFS;
    }
    if (equalsIgnoreCase(name, "fat32") || equalsIgnoreCase(name, "vfat") || equalsIgnoreCase(name, "msdos")) {
        return FileSystemKind::FAT32;
    }
    if (equalsIgnoreCase(name, "exfat")) {
        return FileSystemKind::ExFAT;
    }
    if (equalsIgnoreCase(name, "ext2")) {
        return FileSystemKind::Ext2;
    }
    if (equalsIgnoreCase(name, "ext3")) {
        return FileSystemKind::Ext3;
    }
    if (equalsIgnoreCase(name, "ext4")) {
        return FileSystemKind::Ext4;
    }
    if (equalsIgnoreCase(name, "apfs")) {
        return FileSystemKind::APFS;
    }
    if (equalsIgnoreCase(name, "hfs") || equalsIgnoreCase(name, "hfs+")) {
        return FileSystemKind::HFSPlus;
    }
    if (equalsIgnoreCase(name, "btrfs")) {
        return FileSystemKind::Btrfs;
    }
    if (equalsIgnoreCase(name, "xfs")) {
        return FileSystemKind::XFS;
    }
    if (equalsIgnoreCase(name, "swap")) {
        return FileSystemKind::Swap;
    }

    return FileSystemKind::Unknown;
}

inline FileSystemInfo makeFileSystemInfo(
    FileSystemKind kind,
    std::string name,
    bool native,
    bool canFormat,
    bool canCheck,
    bool canRepair,
    bool canResize,
    bool canGrow,
    bool canShrink,
    bool canConvertInPlace,
    std::vector<std::uint32_t> clusterSizes = {})
{
    FileSystemInfo info;
    info.kind = kind;
    info.name = std::move(name);
    info.native = native;
    info.canFormat = canFormat;
    info.canCheck = canCheck;
    info.canRepair = canRepair;
    info.canResize = canResize;
    info.canGrow = canGrow;
    info.canShrink = canShrink;
    info.canConvertInPlace = canConvertInPlace;
    info.supportedClusterSizesBytes = std::move(clusterSizes);
    return info;
}

inline FileSystemInfo makeObservedFileSystemInfo(std::string name)
{
    FileSystemInfo info;
    info.kind = fileSystemKindFromName(name);
    info.name = std::move(name);
    return info;
}

inline std::vector<FileSystemInfo> commonWindowsFileSystems()
{
    return {
        makeFileSystemInfo(FileSystemKind::NTFS, "NTFS", true, true, true, true, true, true, true, false,
            {512, 1024, 2048, 4096, 8192, 16 * 1024, 32 * 1024, 64 * 1024}),
        makeFileSystemInfo(FileSystemKind::FAT32, "FAT32", true, true, true, true, false, false, false, false,
            {512, 1024, 2048, 4096, 8192, 16 * 1024, 32 * 1024}),
        makeFileSystemInfo(FileSystemKind::ExFAT, "exFAT", true, true, true, true, false, false, false, false,
            {4096, 8192, 16 * 1024, 32 * 1024, 64 * 1024, 128 * 1024}),
    };
}

inline std::vector<FileSystemInfo> commonLinuxFileSystems()
{
    return {
        makeFileSystemInfo(FileSystemKind::Ext4, "ext4", true, true, true, true, true, true, true, false),
        makeFileSystemInfo(FileSystemKind::Btrfs, "Btrfs", true, true, true, true, true, true, true, false),
        makeFileSystemInfo(FileSystemKind::XFS, "XFS", true, true, true, true, true, true, false, false),
        makeFileSystemInfo(FileSystemKind::NTFS, "NTFS", false, true, true, true, true, true, true, false),
        makeFileSystemInfo(FileSystemKind::FAT32, "FAT32", true, true, true, true, false, false, false, false),
        makeFileSystemInfo(FileSystemKind::ExFAT, "exFAT", true, true, true, true, false, false, false, false),
    };
}

inline std::vector<FileSystemInfo> commonMacOSFileSystems()
{
    return {
        makeFileSystemInfo(FileSystemKind::APFS, "APFS", true, true, true, true, true, true, true, false),
        makeFileSystemInfo(FileSystemKind::HFSPlus, "HFS+", true, true, true, true, true, true, true, false),
        makeFileSystemInfo(FileSystemKind::FAT32, "FAT32", true, true, true, true, false, false, false, false),
        makeFileSystemInfo(FileSystemKind::ExFAT, "exFAT", true, true, true, true, false, false, false, false),
    };
}

inline OperationCapability makeOperationCapability(
    DiskOperationKind kind,
    OperationSupport support,
    std::string summary,
    std::vector<std::string> requirements = {})
{
    OperationCapability capability;
    capability.kind = kind;
    capability.support = support;
    capability.risk = operationRisk(kind);
    capability.title = operationName(kind);
    capability.summary = std::move(summary);
    capability.requirements = std::move(requirements);
    return capability;
}

inline OperationValidation makeUnsupportedValidation(const DiskOperationRequest& request)
{
    OperationValidation validation;
    validation.support = OperationSupport::Unsupported;
    validation.risk = operationRisk(request.kind);
    validation.title = operationName(request.kind);
    validation.summary = "Not supported on this backend.";
    validation.canQueue = false;
    validation.canApply = false;
    validation.preview.notes.push_back("No preview is available because this operation is not supported.");

    if (validation.risk == OperationRisk::Destructive || validation.risk == OperationRisk::Critical) {
        validation.warnings.push_back("This operation can destroy data.");
    }

    return validation;
}

inline OperationResult makeUnsupportedResult(const DiskOperationRequest& request)
{
    OperationResult result;
    result.success = false;
    result.changedDiskLayout = false;
    result.message = std::string(operationName(request.kind)) + " is not supported on this backend.";
    result.logLines.push_back(result.message);
    return result;
}

} // namespace spacee::disk::detail
