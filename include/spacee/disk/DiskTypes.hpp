#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace spacee::disk {

enum class VolumeKind {
    Unknown,
    Fixed,
    Removable,
    Network,
    Optical,
    RamDisk
};

enum class PhysicalDiskKind {
    Unknown,
    HDD,
    SSD,
    USB,
    NVMe,
    SDCard,
    VirtualDisk,
    Optical
};

enum class PartitionTableKind {
    Unknown,
    MBR,
    GPT,
    RAW
};

enum class PartitionRole {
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

enum class PartitionStatus {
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

enum class EncryptionKind {
    Unknown,
    None,
    BitLocker,
    LUKS,
    FileVault,
    APFSEncrypted
};

enum class FileSystemKind {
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

enum class SmartHealth {
    Unknown,
    Healthy,
    Warning,
    Critical,
    Unsupported
};

enum class StorageContainerKind {
    Unknown,
    RAID,
    LVMVolumeGroup,
    LVMLogicalVolume,
    DynamicDiskGroup,
    APFSContainer,
    BtrfsVolume,
    VirtualDisk
};

struct DiskSpace {
    std::uintmax_t totalBytes = 0;
    std::uintmax_t freeBytes = 0;
    std::uintmax_t availableBytes = 0;
};

struct FileSystemInfo {
    FileSystemKind kind = FileSystemKind::Unknown;
    std::string name;
    bool native = false;
    bool canFormat = false;
    bool canCheck = false;
    bool canRepair = false;
    bool canResize = false;
    bool canGrow = false;
    bool canShrink = false;
    bool canConvertInPlace = false;
    std::vector<std::uint32_t> supportedClusterSizesBytes;
};

struct DiskVolume {
    std::string id;
    std::string label;
    std::string mountPath;
    std::string fileSystem;
    FileSystemInfo fileSystemInfo;
    VolumeKind kind = VolumeKind::Unknown;
    DiskSpace space;
    bool readOnly = false;
};

struct ByteRange {
    std::uint64_t offsetBytes = 0;
    std::uint64_t sizeBytes = 0;
};

struct SmartAttribute {
    std::string id;
    std::string name;
    std::string rawValue;
    std::optional<std::uint64_t> normalizedValue;
    std::optional<std::uint64_t> worstValue;
    std::optional<std::uint64_t> threshold;
    bool failing = false;
};

struct SmartInfo {
    SmartHealth health = SmartHealth::Unknown;
    std::optional<double> temperatureCelsius;
    std::optional<std::uint64_t> powerOnHours;
    std::optional<std::uint64_t> powerCycleCount;
    std::optional<std::uint64_t> unsafeShutdowns;
    std::optional<std::uint64_t> reallocatedSectors;
    std::optional<std::uint64_t> pendingSectors;
    std::optional<std::uint64_t> mediaErrors;
    std::optional<double> wearPercentage;
    std::optional<std::uint32_t> interfaceSpeedMbps;
    std::string summary;
    std::vector<SmartAttribute> attributes;
};

struct PhysicalDiskInfo {
    std::string id;
    std::string displayName;
    std::string model;
    std::string serialNumber;
    std::string firmwareRevision;
    std::string interfaceName;
    std::string devicePath;
    PhysicalDiskKind kind = PhysicalDiskKind::Unknown;
    PartitionTableKind partitionTable = PartitionTableKind::Unknown;
    std::uint64_t sizeBytes = 0;
    std::uint32_t sectorSizeBytes = 0;
    std::uint32_t physicalSectorSizeBytes = 0;
    std::optional<std::uint32_t> interfaceSpeedMbps;
    bool removable = false;
    bool readOnly = false;
    bool systemDisk = false;
    SmartInfo smart;
};

struct PartitionInfo {
    std::string id;
    std::string diskId;
    std::string displayName;
    std::string label;
    std::string mountPath;
    std::string driveLetter;
    std::string fileSystem;
    FileSystemInfo fileSystemInfo;
    std::string typeName;
    std::string typeGuid;
    std::string partitionGuid;
    PartitionRole role = PartitionRole::Unknown;
    PartitionStatus status = PartitionStatus::Unknown;
    EncryptionKind encryption = EncryptionKind::Unknown;
    ByteRange range;
    std::uint64_t availableBytes = 0;
    std::uint64_t freeBytes = 0;
    bool active = false;
    bool boot = false;
    bool system = false;
    bool readOnly = false;
    bool alignedForSsd = true;
};

struct StorageContainer {
    std::string id;
    std::string displayName;
    StorageContainerKind kind = StorageContainerKind::Unknown;
    std::uint64_t sizeBytes = 0;
    std::uint64_t freeBytes = 0;
    std::vector<std::string> memberDiskIds;
    std::vector<std::string> memberPartitionIds;
};

struct PhysicalDisk {
    PhysicalDiskInfo info;
    std::vector<PartitionInfo> partitions;
    std::vector<ByteRange> unallocatedRanges;
    std::vector<StorageContainer> containers;
};

enum class DiskOperationKind {
    CreatePartition,
    DeletePartition,
    FormatPartition,
    ChangeDriveLetter,
    RenameVolume,
    ResizePartition,
    ExtendPartition,
    ShrinkPartition,
    MovePartition,
    MergePartitions,
    SplitPartition,
    ClonePartition,
    ConvertPartitionTable,
    SetActivePartition,
    CheckFileSystem,
    BackupPartitionTable,
    CloneDisk,
    MigrateOperatingSystem,
    CreateBootableUsb,
    RecoverDeletedPartitions,
    WorkWithRaidLvmDynamicDisk,
    SecureEraseDisk,
    ConvertFileSystem,
    AttachVirtualDisk,
    DetachVirtualDisk,
    CheckBadSectors
};

enum class OperationRisk {
    ReadOnly,
    Low,
    Destructive,
    Critical
};

enum class OperationSupport {
    Supported,
    RequiresElevation,
    RequiresExternalTool,
    Unsupported,
    BlockedBySafety
};

enum class PartitionTableConversionTarget {
    Unknown,
    MBR,
    GPT
};

enum class ResizeMode {
    AbsoluteSize,
    GrowBy,
    ShrinkBy
};

enum class WipeMethod {
    Quick,
    ZeroFill,
    RandomData,
    SecureErase
};

enum class CloneMode {
    UsedSpaceOnly,
    SectorBySector
};

struct DiskOperationRequest {
    DiskOperationKind kind = DiskOperationKind::CheckFileSystem;
    std::string targetDiskId;
    std::string targetPartitionId;
    std::string secondaryTargetId;
    std::string sourceImagePath;
    std::string targetImagePath;
    std::string backupPath;
    std::string fileSystem;
    FileSystemKind fileSystemKind = FileSystemKind::Unknown;
    std::string label;
    std::string driveLetter;
    std::uint64_t startOffsetBytes = 0;
    std::uint64_t sizeBytes = 0;
    std::uint64_t deltaBytes = 0;
    std::uint32_t clusterSizeBytes = 0;
    PartitionTableConversionTarget conversionTarget = PartitionTableConversionTarget::Unknown;
    ResizeMode resizeMode = ResizeMode::AbsoluteSize;
    WipeMethod wipeMethod = WipeMethod::Quick;
    CloneMode cloneMode = CloneMode::UsedSpaceOnly;
    std::vector<ByteRange> splitLayout;
    bool quickFormat = true;
    bool force = false;
    bool dryRun = false;
};

struct DiskLayoutPreview {
    std::vector<PhysicalDisk> before;
    std::vector<PhysicalDisk> after;
    std::vector<std::string> notes;
};

struct OperationValidation {
    OperationSupport support = OperationSupport::Unsupported;
    OperationRisk risk = OperationRisk::ReadOnly;
    std::string title;
    std::string summary;
    std::vector<std::string> warnings;
    DiskLayoutPreview preview;
    bool canQueue = false;
    bool canApply = false;
};

struct OperationResult {
    bool success = false;
    bool changedDiskLayout = false;
    std::string message;
    std::vector<std::string> logLines;
};

struct OperationCapability {
    DiskOperationKind kind = DiskOperationKind::CheckFileSystem;
    OperationSupport support = OperationSupport::Unsupported;
    OperationRisk risk = OperationRisk::ReadOnly;
    std::string title;
    std::string summary;
    std::vector<std::string> requirements;
};

struct DiskServiceCapabilities {
    std::string platformName;
    bool requiresElevationForMutations = true;
    bool canDetectSystemPartitions = false;
    bool canDetectEncryption = false;
    bool canReadSmart = false;
    bool canEstimateOperationTime = false;
    std::vector<FileSystemInfo> fileSystems;
    std::vector<OperationCapability> operations;
};

} // namespace spacee::disk
