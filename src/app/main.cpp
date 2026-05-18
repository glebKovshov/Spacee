#include "spacee/disk/DiskServiceFactory.hpp"
#include "spacee/disk/OperationPlanner.hpp"
#include "spacee/ui/UiHostFactory.hpp"

#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

spacee::ui::VolumeViewKind toUiKind(spacee::disk::VolumeKind kind)
{
    switch (kind) {
    case spacee::disk::VolumeKind::Fixed:
        return spacee::ui::VolumeViewKind::Fixed;
    case spacee::disk::VolumeKind::Removable:
        return spacee::ui::VolumeViewKind::Removable;
    case spacee::disk::VolumeKind::Network:
        return spacee::ui::VolumeViewKind::Network;
    case spacee::disk::VolumeKind::Optical:
        return spacee::ui::VolumeViewKind::Optical;
    case spacee::disk::VolumeKind::RamDisk:
        return spacee::ui::VolumeViewKind::RamDisk;
    case spacee::disk::VolumeKind::Unknown:
        return spacee::ui::VolumeViewKind::Unknown;
    }

    return spacee::ui::VolumeViewKind::Unknown;
}

spacee::ui::DiskViewKind toUiKind(spacee::disk::PhysicalDiskKind kind)
{
    switch (kind) {
    case spacee::disk::PhysicalDiskKind::HDD:
        return spacee::ui::DiskViewKind::HDD;
    case spacee::disk::PhysicalDiskKind::SSD:
        return spacee::ui::DiskViewKind::SSD;
    case spacee::disk::PhysicalDiskKind::USB:
        return spacee::ui::DiskViewKind::USB;
    case spacee::disk::PhysicalDiskKind::NVMe:
        return spacee::ui::DiskViewKind::NVMe;
    case spacee::disk::PhysicalDiskKind::SDCard:
        return spacee::ui::DiskViewKind::SDCard;
    case spacee::disk::PhysicalDiskKind::VirtualDisk:
        return spacee::ui::DiskViewKind::VirtualDisk;
    case spacee::disk::PhysicalDiskKind::Optical:
        return spacee::ui::DiskViewKind::Optical;
    case spacee::disk::PhysicalDiskKind::Unknown:
        return spacee::ui::DiskViewKind::Unknown;
    }

    return spacee::ui::DiskViewKind::Unknown;
}

spacee::ui::PartitionViewStatus toUiStatus(spacee::disk::PartitionStatus status)
{
    switch (status) {
    case spacee::disk::PartitionStatus::Healthy:
        return spacee::ui::PartitionViewStatus::Healthy;
    case spacee::disk::PartitionStatus::Unallocated:
        return spacee::ui::PartitionViewStatus::Unallocated;
    case spacee::disk::PartitionStatus::System:
        return spacee::ui::PartitionViewStatus::System;
    case spacee::disk::PartitionStatus::Boot:
        return spacee::ui::PartitionViewStatus::Boot;
    case spacee::disk::PartitionStatus::Recovery:
        return spacee::ui::PartitionViewStatus::Recovery;
    case spacee::disk::PartitionStatus::Offline:
        return spacee::ui::PartitionViewStatus::Offline;
    case spacee::disk::PartitionStatus::InUse:
        return spacee::ui::PartitionViewStatus::InUse;
    case spacee::disk::PartitionStatus::ReadOnly:
        return spacee::ui::PartitionViewStatus::ReadOnly;
    case spacee::disk::PartitionStatus::Unknown:
        return spacee::ui::PartitionViewStatus::Unknown;
    }

    return spacee::ui::PartitionViewStatus::Unknown;
}

spacee::ui::PartitionViewRole toUiRole(spacee::disk::PartitionRole role)
{
    switch (role) {
    case spacee::disk::PartitionRole::EFI:
        return spacee::ui::PartitionViewRole::EFI;
    case spacee::disk::PartitionRole::Recovery:
        return spacee::ui::PartitionViewRole::Recovery;
    case spacee::disk::PartitionRole::MSR:
        return spacee::ui::PartitionViewRole::MSR;
    case spacee::disk::PartitionRole::Data:
        return spacee::ui::PartitionViewRole::Data;
    case spacee::disk::PartitionRole::Swap:
        return spacee::ui::PartitionViewRole::Swap;
    case spacee::disk::PartitionRole::System:
        return spacee::ui::PartitionViewRole::System;
    case spacee::disk::PartitionRole::Boot:
        return spacee::ui::PartitionViewRole::Boot;
    case spacee::disk::PartitionRole::Reserved:
        return spacee::ui::PartitionViewRole::Reserved;
    case spacee::disk::PartitionRole::LinuxFilesystem:
        return spacee::ui::PartitionViewRole::LinuxFilesystem;
    case spacee::disk::PartitionRole::APFS:
        return spacee::ui::PartitionViewRole::APFS;
    case spacee::disk::PartitionRole::HFS:
        return spacee::ui::PartitionViewRole::HFS;
    case spacee::disk::PartitionRole::LVM:
        return spacee::ui::PartitionViewRole::LVM;
    case spacee::disk::PartitionRole::RAID:
        return spacee::ui::PartitionViewRole::RAID;
    case spacee::disk::PartitionRole::Unknown:
        return spacee::ui::PartitionViewRole::Unknown;
    }

    return spacee::ui::PartitionViewRole::Unknown;
}

spacee::ui::EncryptionViewKind toUiEncryption(spacee::disk::EncryptionKind encryption)
{
    switch (encryption) {
    case spacee::disk::EncryptionKind::None:
        return spacee::ui::EncryptionViewKind::None;
    case spacee::disk::EncryptionKind::BitLocker:
        return spacee::ui::EncryptionViewKind::BitLocker;
    case spacee::disk::EncryptionKind::LUKS:
        return spacee::ui::EncryptionViewKind::LUKS;
    case spacee::disk::EncryptionKind::FileVault:
        return spacee::ui::EncryptionViewKind::FileVault;
    case spacee::disk::EncryptionKind::APFSEncrypted:
        return spacee::ui::EncryptionViewKind::APFSEncrypted;
    case spacee::disk::EncryptionKind::Unknown:
        return spacee::ui::EncryptionViewKind::Unknown;
    }

    return spacee::ui::EncryptionViewKind::Unknown;
}

spacee::ui::FileSystemViewKind toUiFileSystem(spacee::disk::FileSystemKind fileSystem)
{
    switch (fileSystem) {
    case spacee::disk::FileSystemKind::None:
        return spacee::ui::FileSystemViewKind::None;
    case spacee::disk::FileSystemKind::NTFS:
        return spacee::ui::FileSystemViewKind::NTFS;
    case spacee::disk::FileSystemKind::FAT32:
        return spacee::ui::FileSystemViewKind::FAT32;
    case spacee::disk::FileSystemKind::ExFAT:
        return spacee::ui::FileSystemViewKind::ExFAT;
    case spacee::disk::FileSystemKind::Ext2:
        return spacee::ui::FileSystemViewKind::Ext2;
    case spacee::disk::FileSystemKind::Ext3:
        return spacee::ui::FileSystemViewKind::Ext3;
    case spacee::disk::FileSystemKind::Ext4:
        return spacee::ui::FileSystemViewKind::Ext4;
    case spacee::disk::FileSystemKind::APFS:
        return spacee::ui::FileSystemViewKind::APFS;
    case spacee::disk::FileSystemKind::HFSPlus:
        return spacee::ui::FileSystemViewKind::HFSPlus;
    case spacee::disk::FileSystemKind::Btrfs:
        return spacee::ui::FileSystemViewKind::Btrfs;
    case spacee::disk::FileSystemKind::XFS:
        return spacee::ui::FileSystemViewKind::XFS;
    case spacee::disk::FileSystemKind::Swap:
        return spacee::ui::FileSystemViewKind::Swap;
    case spacee::disk::FileSystemKind::Raw:
        return spacee::ui::FileSystemViewKind::Raw;
    case spacee::disk::FileSystemKind::Unknown:
        return spacee::ui::FileSystemViewKind::Unknown;
    }

    return spacee::ui::FileSystemViewKind::Unknown;
}

spacee::ui::SmartViewHealth toUiSmartHealth(spacee::disk::SmartHealth health)
{
    switch (health) {
    case spacee::disk::SmartHealth::Healthy:
        return spacee::ui::SmartViewHealth::Healthy;
    case spacee::disk::SmartHealth::Warning:
        return spacee::ui::SmartViewHealth::Warning;
    case spacee::disk::SmartHealth::Critical:
        return spacee::ui::SmartViewHealth::Critical;
    case spacee::disk::SmartHealth::Unsupported:
        return spacee::ui::SmartViewHealth::Unsupported;
    case spacee::disk::SmartHealth::Unknown:
        return spacee::ui::SmartViewHealth::Unknown;
    }

    return spacee::ui::SmartViewHealth::Unknown;
}

spacee::ui::OperationViewSupport toUiSupport(spacee::disk::OperationSupport support)
{
    switch (support) {
    case spacee::disk::OperationSupport::Supported:
        return spacee::ui::OperationViewSupport::Supported;
    case spacee::disk::OperationSupport::RequiresElevation:
        return spacee::ui::OperationViewSupport::RequiresElevation;
    case spacee::disk::OperationSupport::RequiresExternalTool:
        return spacee::ui::OperationViewSupport::RequiresExternalTool;
    case spacee::disk::OperationSupport::Unsupported:
        return spacee::ui::OperationViewSupport::Unsupported;
    case spacee::disk::OperationSupport::BlockedBySafety:
        return spacee::ui::OperationViewSupport::BlockedBySafety;
    }

    return spacee::ui::OperationViewSupport::Unsupported;
}

std::string partitionTableName(spacee::disk::PartitionTableKind kind)
{
    switch (kind) {
    case spacee::disk::PartitionTableKind::MBR:
        return "MBR";
    case spacee::disk::PartitionTableKind::GPT:
        return "GPT";
    case spacee::disk::PartitionTableKind::RAW:
        return "RAW";
    case spacee::disk::PartitionTableKind::Unknown:
        return "Unknown";
    }

    return "Unknown";
}

std::string optionalInteger(std::optional<std::uint64_t> value)
{
    return value ? std::to_string(*value) : std::string();
}

std::string optionalInteger(std::optional<std::uint32_t> value)
{
    return value ? std::to_string(*value) : std::string();
}

std::string optionalDouble(std::optional<double> value, const char* suffix)
{
    if (!value) {
        return {};
    }

    std::ostringstream stream;
    stream.precision(1);
    stream << std::fixed << *value << suffix;
    return stream.str();
}

spacee::ui::SmartViewModel toUiSmart(const spacee::disk::SmartInfo& smart)
{
    spacee::ui::SmartViewModel model;
    model.health = toUiSmartHealth(smart.health);
    model.summary = smart.summary;
    model.temperature = optionalDouble(smart.temperatureCelsius, " C");
    model.powerOnHours = optionalInteger(smart.powerOnHours);
    model.powerCycles = optionalInteger(smart.powerCycleCount);
    model.unsafeShutdowns = optionalInteger(smart.unsafeShutdowns);
    model.reallocatedSectors = optionalInteger(smart.reallocatedSectors);
    model.pendingSectors = optionalInteger(smart.pendingSectors);
    model.mediaErrors = optionalInteger(smart.mediaErrors);
    model.wear = optionalDouble(smart.wearPercentage, "%");
    model.interfaceSpeed = smart.interfaceSpeedMbps ? std::to_string(*smart.interfaceSpeedMbps) + " Mbps" : std::string();

    for (const auto& attribute : smart.attributes) {
        model.attributes.push_back(spacee::ui::SmartAttributeViewModel{
            attribute.id,
            attribute.name,
            attribute.rawValue,
            attribute.failing,
        });
    }

    return model;
}

spacee::ui::OperationViewRisk toUiRisk(spacee::disk::OperationRisk risk)
{
    switch (risk) {
    case spacee::disk::OperationRisk::ReadOnly:
        return spacee::ui::OperationViewRisk::ReadOnly;
    case spacee::disk::OperationRisk::Low:
        return spacee::ui::OperationViewRisk::Low;
    case spacee::disk::OperationRisk::Destructive:
        return spacee::ui::OperationViewRisk::Destructive;
    case spacee::disk::OperationRisk::Critical:
        return spacee::ui::OperationViewRisk::Critical;
    }

    return spacee::ui::OperationViewRisk::ReadOnly;
}

std::vector<spacee::ui::VolumeViewModel> toViewModels(
    const std::vector<spacee::disk::DiskVolume>& volumes)
{
    std::vector<spacee::ui::VolumeViewModel> models;
    models.reserve(volumes.size());

    for (const auto& volume : volumes) {
        spacee::ui::VolumeViewModel model;
        model.id = volume.id;
        model.label = volume.label;
        model.mountPath = volume.mountPath;
        model.fileSystem = volume.fileSystem;
        model.fileSystemKind = toUiFileSystem(volume.fileSystemInfo.kind);
        model.kind = toUiKind(volume.kind);
        model.totalBytes = volume.space.totalBytes;
        model.freeBytes = volume.space.freeBytes;
        model.availableBytes = volume.space.availableBytes;
        model.readOnly = volume.readOnly;
        models.push_back(std::move(model));
    }

    return models;
}

std::vector<spacee::ui::DiskViewModel> toDiskViewModels(
    const std::vector<spacee::disk::PhysicalDisk>& disks)
{
    std::vector<spacee::ui::DiskViewModel> models;
    models.reserve(disks.size());

    for (const auto& disk : disks) {
        spacee::ui::DiskViewModel model;
        model.id = disk.info.id;
        model.displayName = disk.info.displayName;
        model.model = disk.info.model;
        model.serialNumber = disk.info.serialNumber;
        model.interfaceName = disk.info.interfaceName;
        model.devicePath = disk.info.devicePath;
        model.kind = toUiKind(disk.info.kind);
        model.partitionTable = partitionTableName(disk.info.partitionTable);
        model.sizeBytes = disk.info.sizeBytes;
        model.sectorSizeBytes = disk.info.sectorSizeBytes;
        model.physicalSectorSizeBytes = disk.info.physicalSectorSizeBytes;
        model.firmwareRevision = disk.info.firmwareRevision;
        model.interfaceSpeed = disk.info.interfaceSpeedMbps ? std::to_string(*disk.info.interfaceSpeedMbps) + " Mbps" : std::string();
        model.removable = disk.info.removable;
        model.readOnly = disk.info.readOnly;
        model.systemDisk = disk.info.systemDisk;
        model.smart = toUiSmart(disk.info.smart);

        for (const auto& partition : disk.partitions) {
            spacee::ui::PartitionViewModel partitionModel;
            partitionModel.id = partition.id;
            partitionModel.label = partition.label.empty() ? partition.displayName : partition.label;
            partitionModel.mountPath = partition.mountPath;
            partitionModel.driveLetter = partition.driveLetter;
            partitionModel.fileSystem = partition.fileSystem;
            partitionModel.fileSystemKind = toUiFileSystem(partition.fileSystemInfo.kind);
            partitionModel.typeName = partition.typeName;
            partitionModel.typeGuid = partition.typeGuid;
            partitionModel.partitionGuid = partition.partitionGuid;
            partitionModel.role = toUiRole(partition.role);
            partitionModel.status = toUiStatus(partition.status);
            partitionModel.encryption = toUiEncryption(partition.encryption);
            partitionModel.offsetBytes = partition.range.offsetBytes;
            partitionModel.sizeBytes = partition.range.sizeBytes;
            partitionModel.availableBytes = partition.availableBytes;
            partitionModel.freeBytes = partition.freeBytes;
            partitionModel.active = partition.active;
            partitionModel.boot = partition.boot;
            partitionModel.system = partition.system;
            partitionModel.readOnly = partition.readOnly;
            partitionModel.alignedForSsd = partition.alignedForSsd;
            model.partitions.push_back(std::move(partitionModel));
        }

        for (const auto& range : disk.unallocatedRanges) {
            model.unallocatedRanges.push_back(spacee::ui::RangeViewModel{
                range.offsetBytes,
                range.sizeBytes,
            });
        }

        models.push_back(std::move(model));
    }

    return models;
}

std::vector<spacee::ui::OperationViewModel> toOperationViewModels(
    const std::vector<spacee::disk::QueuedOperation>& operations)
{
    std::vector<spacee::ui::OperationViewModel> models;
    models.reserve(operations.size());

    for (const auto& operation : operations) {
        std::string status = "Planned";
        if (operation.status == spacee::disk::QueuedOperationStatus::Blocked) {
            status = "Blocked";
        } else if (operation.status == spacee::disk::QueuedOperationStatus::Failed) {
            status = "Failed";
        }

        models.push_back(spacee::ui::OperationViewModel{
            operation.id,
            operation.validation.title,
            operation.validation.summary,
            status,
            toUiRisk(operation.validation.risk),
            operation.validation.warnings,
            operation.validation.preview.notes,
        });
    }

    return models;
}

std::vector<spacee::ui::OperationCatalogItemViewModel> operationCatalog(
    const spacee::disk::DiskServiceCapabilities& capabilities)
{
    std::vector<spacee::ui::OperationCatalogItemViewModel> catalog;
    catalog.reserve(capabilities.operations.size());

    for (const auto& capability : capabilities.operations) {
        catalog.push_back(spacee::ui::OperationCatalogItemViewModel{
            capability.title,
            capability.summary,
            toUiRisk(capability.risk),
            toUiSupport(capability.support),
            capability.requirements,
        });
    }

    return catalog;
}

} // namespace

int main()
{
    auto diskService = spacee::disk::createDiskService();
    spacee::disk::OperationPlanner planner(*diskService);
    auto uiHost = spacee::ui::createUiHost();

    uiHost->initialize(spacee::ui::WindowOptions{
        "Spacee",
        1100,
        720,
        spacee::ui::makeSpaceeLightTheme(),
    });
    uiHost->setOperationCatalog(operationCatalog(diskService->capabilities()));
    uiHost->setReadOnlyMode(planner.readOnlyMode());

    uiHost->setCommandHandler([&diskService, &planner, &uiHost](spacee::ui::UiCommand command) {
        switch (command) {
        case spacee::ui::UiCommand::RefreshVolumes:
            uiHost->setVolumes(toViewModels(diskService->listVolumes()));
            uiHost->setDisks(toDiskViewModels(diskService->listPhysicalDisks()));
            uiHost->setOperationQueue(toOperationViewModels(planner.queue()));
            return;
        case spacee::ui::UiCommand::ApplyOperations:
            planner.apply();
            uiHost->setOperationQueue(toOperationViewModels(planner.queue()));
            uiHost->setDisks(toDiskViewModels(diskService->listPhysicalDisks()));
            return;
        case spacee::ui::UiCommand::ClearOperations:
            planner.clear();
            uiHost->setOperationQueue(toOperationViewModels(planner.queue()));
            return;
        case spacee::ui::UiCommand::ToggleReadOnlyMode:
            planner.setReadOnlyMode(!planner.readOnlyMode());
            uiHost->setReadOnlyMode(planner.readOnlyMode());
            return;
        case spacee::ui::UiCommand::Quit:
            return;
        }
    });

    uiHost->show();
    return uiHost->run();
}
