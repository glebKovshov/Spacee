#pragma once

#include "spacee/ui/Theme.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace spacee::ui {

enum class UiCommand {
    RefreshVolumes,
    ApplyOperations,
    ClearOperations,
    ToggleReadOnlyMode,
    Quit
};

enum class MessageKind {
    Info,
    Warning,
    Error
};

enum class VolumeViewKind {
    Unknown,
    Fixed,
    Removable,
    Network,
    Optical,
    RamDisk
};

enum class DiskViewKind {
    Unknown,
    HDD,
    SSD,
    USB,
    NVMe,
    SDCard,
    VirtualDisk,
    Optical
};

enum class PartitionViewStatus {
    Unknown,
    Healthy,
    Unallocated,
    System,
    Boot,
    Recovery,
    Offline,
    InUse,
    ReadOnly
};

enum class PartitionViewRole {
    Unknown,
    EFI,
    Recovery,
    MSR,
    Data,
    Swap,
    System,
    Boot,
    Reserved,
    LinuxFilesystem,
    APFS,
    HFS,
    LVM,
    RAID
};

enum class EncryptionViewKind {
    Unknown,
    None,
    BitLocker,
    LUKS,
    FileVault,
    APFSEncrypted
};

enum class FileSystemViewKind {
    Unknown,
    None,
    NTFS,
    FAT32,
    ExFAT,
    Ext2,
    Ext3,
    Ext4,
    APFS,
    HFSPlus,
    Btrfs,
    XFS,
    Swap,
    Raw
};

enum class SmartViewHealth {
    Unknown,
    Healthy,
    Warning,
    Critical,
    Unsupported
};

enum class OperationViewRisk {
    ReadOnly,
    Low,
    Destructive,
    Critical
};

enum class OperationViewSupport {
    Supported,
    RequiresElevation,
    RequiresExternalTool,
    Unsupported,
    BlockedBySafety
};

struct WindowOptions {
    std::string title = "Spacee";
    int width = 1100;
    int height = 720;
    Theme theme = makeSpaceeLightTheme();
};

struct UiMessage {
    MessageKind kind = MessageKind::Info;
    std::string title;
    std::string body;
};

struct VolumeViewModel {
    std::string id;
    std::string label;
    std::string mountPath;
    std::string fileSystem;
    FileSystemViewKind fileSystemKind = FileSystemViewKind::Unknown;
    VolumeViewKind kind = VolumeViewKind::Unknown;
    std::uintmax_t totalBytes = 0;
    std::uintmax_t freeBytes = 0;
    std::uintmax_t availableBytes = 0;
    bool readOnly = false;
};

struct SmartAttributeViewModel {
    std::string id;
    std::string name;
    std::string rawValue;
    bool failing = false;
};

struct SmartViewModel {
    SmartViewHealth health = SmartViewHealth::Unknown;
    std::string summary;
    std::string temperature;
    std::string powerOnHours;
    std::string powerCycles;
    std::string unsafeShutdowns;
    std::string reallocatedSectors;
    std::string pendingSectors;
    std::string mediaErrors;
    std::string wear;
    std::string interfaceSpeed;
    std::vector<SmartAttributeViewModel> attributes;
};

struct PartitionViewModel {
    std::string id;
    std::string label;
    std::string mountPath;
    std::string driveLetter;
    std::string fileSystem;
    FileSystemViewKind fileSystemKind = FileSystemViewKind::Unknown;
    std::string typeName;
    std::string typeGuid;
    std::string partitionGuid;
    PartitionViewRole role = PartitionViewRole::Unknown;
    PartitionViewStatus status = PartitionViewStatus::Unknown;
    EncryptionViewKind encryption = EncryptionViewKind::Unknown;
    std::uint64_t offsetBytes = 0;
    std::uint64_t sizeBytes = 0;
    std::uint64_t availableBytes = 0;
    std::uint64_t freeBytes = 0;
    bool active = false;
    bool boot = false;
    bool system = false;
    bool readOnly = false;
    bool alignedForSsd = true;
};

struct RangeViewModel {
    std::uint64_t offsetBytes = 0;
    std::uint64_t sizeBytes = 0;
};

struct DiskViewModel {
    std::string id;
    std::string displayName;
    std::string model;
    std::string serialNumber;
    std::string interfaceName;
    std::string devicePath;
    DiskViewKind kind = DiskViewKind::Unknown;
    std::string partitionTable;
    std::uint64_t sizeBytes = 0;
    std::uint32_t sectorSizeBytes = 0;
    std::uint32_t physicalSectorSizeBytes = 0;
    std::string firmwareRevision;
    std::string interfaceSpeed;
    bool removable = false;
    bool readOnly = false;
    bool systemDisk = false;
    SmartViewModel smart;
    std::vector<PartitionViewModel> partitions;
    std::vector<RangeViewModel> unallocatedRanges;
};

struct OperationViewModel {
    std::uint64_t id = 0;
    std::string title;
    std::string summary;
    std::string status;
    OperationViewRisk risk = OperationViewRisk::ReadOnly;
    std::vector<std::string> warnings;
    std::vector<std::string> previewNotes;
};

struct OperationCatalogItemViewModel {
    std::string title;
    std::string summary;
    OperationViewRisk risk = OperationViewRisk::ReadOnly;
    OperationViewSupport support = OperationViewSupport::Unsupported;
    std::vector<std::string> requirements;
};

using UiCommandHandler = std::function<void(UiCommand)>;

class IUiHost {
public:
    virtual ~IUiHost() = default;

    virtual void initialize(WindowOptions options) = 0;
    virtual void setCommandHandler(UiCommandHandler handler) = 0;
    virtual void setVolumes(std::vector<VolumeViewModel> volumes) = 0;
    virtual void setDisks(std::vector<DiskViewModel> disks) = 0;
    virtual void setOperationQueue(std::vector<OperationViewModel> operations) = 0;
    virtual void setOperationCatalog(std::vector<OperationCatalogItemViewModel> operations) = 0;
    virtual void setReadOnlyMode(bool enabled) = 0;
    virtual void show() = 0;
    virtual void notify(UiMessage message) = 0;
    virtual int run() = 0;
};

} // namespace spacee::ui
