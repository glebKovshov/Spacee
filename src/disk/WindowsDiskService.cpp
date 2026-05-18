#include "PlatformDiskService.hpp"
#include "OperationValidation.hpp"
#include "VolumeLookup.hpp"

#include <windows.h>
#include <winioctl.h>

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace spacee::disk {
namespace {

std::string toUtf8(std::wstring_view text)
{
    if (text.empty()) {
        return {};
    }

    const int length = WideCharToMultiByte(
        CP_UTF8,
        0,
        text.data(),
        static_cast<int>(text.size()),
        nullptr,
        0,
        nullptr,
        nullptr);

    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(
        CP_UTF8,
        0,
        text.data(),
        static_cast<int>(text.size()),
        result.data(),
        length,
        nullptr,
        nullptr);

    return result;
}

VolumeKind mapDriveType(UINT driveType)
{
    switch (driveType) {
    case DRIVE_FIXED:
        return VolumeKind::Fixed;
    case DRIVE_REMOVABLE:
        return VolumeKind::Removable;
    case DRIVE_REMOTE:
        return VolumeKind::Network;
    case DRIVE_CDROM:
        return VolumeKind::Optical;
    case DRIVE_RAMDISK:
        return VolumeKind::RamDisk;
    default:
        return VolumeKind::Unknown;
    }
}

PhysicalDiskKind mapBusType(STORAGE_BUS_TYPE busType)
{
    switch (busType) {
    case BusTypeUsb:
        return PhysicalDiskKind::USB;
    case BusTypeNvme:
        return PhysicalDiskKind::NVMe;
    case BusTypeSd:
    case BusTypeMmc:
        return PhysicalDiskKind::SDCard;
    case BusTypeFileBackedVirtual:
    case BusTypeSpaces:
        return PhysicalDiskKind::VirtualDisk;
    default:
        return PhysicalDiskKind::Unknown;
    }
}

std::string busTypeName(STORAGE_BUS_TYPE busType)
{
    switch (busType) {
    case BusTypeScsi:
        return "SCSI";
    case BusTypeAta:
        return "ATA";
    case BusTypeSata:
        return "SATA";
    case BusTypeUsb:
        return "USB";
    case BusTypeSd:
        return "SD";
    case BusTypeMmc:
        return "MMC";
    case BusTypeVirtual:
        return "Virtual";
    case BusTypeFileBackedVirtual:
        return "VHD/VHDX";
    case BusTypeSpaces:
        return "Storage Spaces";
    case BusTypeNvme:
        return "NVMe";
    default:
        return "Unknown";
    }
}

std::string readDescriptorString(const std::vector<unsigned char>& buffer, DWORD offset)
{
    if (offset == 0 || offset >= buffer.size()) {
        return {};
    }

    const auto* text = reinterpret_cast<const char*>(buffer.data() + offset);
    return text;
}

std::wstring toWide(std::string_view text)
{
    if (text.empty()) {
        return {};
    }

    const int length = MultiByteToWideChar(
        CP_UTF8,
        0,
        text.data(),
        static_cast<int>(text.size()),
        nullptr,
        0);
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(
        CP_UTF8,
        0,
        text.data(),
        static_cast<int>(text.size()),
        result.data(),
        length);
    return result;
}

std::string quoteDiskPartValue(std::string value)
{
    value.erase(std::remove(value.begin(), value.end(), '"'), value.end());
    return "\"" + value + "\"";
}

std::optional<std::uint32_t> parseDiskNumber(const std::string& diskId)
{
    static const std::string prefix = "physical:";
    if (diskId.rfind(prefix, 0) != 0) {
        return std::nullopt;
    }

    try {
        return static_cast<std::uint32_t>(std::stoul(diskId.substr(prefix.size())));
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::uint32_t> parsePartitionNumber(const std::string& partitionId)
{
    const auto marker = partitionId.find("/partition/");
    if (marker == std::string::npos) {
        return std::nullopt;
    }

    try {
        return static_cast<std::uint32_t>(std::stoul(partitionId.substr(marker + 11)));
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> diskIdFromPartitionId(const std::string& partitionId)
{
    const auto marker = partitionId.find("/partition/");
    if (marker == std::string::npos) {
        return std::nullopt;
    }

    return partitionId.substr(0, marker);
}

std::uint64_t bytesToMegabytes(std::uint64_t bytes)
{
    return bytes / (1024ULL * 1024ULL);
}

std::optional<PartitionInfo> findPartitionById(
    const std::vector<PhysicalDisk>& disks,
    const std::string& partitionId)
{
    for (const auto& disk : disks) {
        for (const auto& partition : disk.partitions) {
            if (partition.id == partitionId) {
                return partition;
            }
        }
    }

    return std::nullopt;
}

std::optional<PhysicalDisk> findDiskById(const std::vector<PhysicalDisk>& disks, const std::string& diskId)
{
    for (const auto& disk : disks) {
        if (disk.info.id == diskId) {
            return disk;
        }
    }

    return std::nullopt;
}

bool isProtectedPartition(const PartitionInfo& partition)
{
    return partition.system || partition.boot || partition.readOnly || partition.role == PartitionRole::EFI
        || partition.role == PartitionRole::MSR || partition.role == PartitionRole::Recovery
        || partition.status == PartitionStatus::System || partition.status == PartitionStatus::Boot
        || partition.status == PartitionStatus::Recovery || partition.status == PartitionStatus::ReadOnly;
}

struct ProcessResult {
    DWORD exitCode = 1;
    std::string output;
};

ProcessResult runCommand(const std::wstring& commandLine)
{
    wchar_t tempPath[MAX_PATH + 1] = {};
    wchar_t tempFile[MAX_PATH + 1] = {};
    GetTempPathW(static_cast<DWORD>(std::size(tempPath)), tempPath);
    GetTempFileNameW(tempPath, L"spc", 0, tempFile);

    const std::wstring wrapped = L"cmd.exe /C " + commandLine + L" > \"" + tempFile + L"\" 2>&1";
    std::wstring mutableCommand = wrapped;

    STARTUPINFOW startup {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process {};

    ProcessResult result;
    if (!CreateProcessW(
            nullptr,
            mutableCommand.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NO_WINDOW,
            nullptr,
            nullptr,
            &startup,
            &process)) {
        DeleteFileW(tempFile);
        result.output = "Failed to start command.";
        return result;
    }

    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &result.exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    HANDLE file = CreateFileW(tempFile, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD size = GetFileSize(file, nullptr);
        std::string output(size, '\0');
        DWORD read = 0;
        ReadFile(file, output.data(), size, &read, nullptr);
        output.resize(read);
        result.output = output;
        CloseHandle(file);
    }

    DeleteFileW(tempFile);
    return result;
}

OperationResult runDiskPartScript(const std::vector<std::string>& lines)
{
    wchar_t tempPath[MAX_PATH + 1] = {};
    wchar_t scriptPath[MAX_PATH + 1] = {};
    GetTempPathW(static_cast<DWORD>(std::size(tempPath)), tempPath);
    GetTempFileNameW(tempPath, L"sdp", 0, scriptPath);

    {
        std::ofstream script(scriptPath, std::ios::binary);
        for (const auto& line : lines) {
            script << line << "\r\n";
        }
    }

    const auto commandResult = runCommand(L"diskpart /s \"" + std::wstring(scriptPath) + L"\"");
    DeleteFileW(scriptPath);

    OperationResult result;
    result.success = commandResult.exitCode == 0;
    result.changedDiskLayout = result.success;
    result.message = result.success ? "Operation completed." : "Operation failed.";
    result.logLines = lines;
    result.logLines.push_back(commandResult.output);
    return result;
}

bool equalGuid(const GUID& left, const GUID& right)
{
    return left.Data1 == right.Data1 && left.Data2 == right.Data2 && left.Data3 == right.Data3
        && std::equal(std::begin(left.Data4), std::end(left.Data4), std::begin(right.Data4));
}

GUID makeGuid(
    unsigned long data1,
    unsigned short data2,
    unsigned short data3,
    unsigned char d0,
    unsigned char d1,
    unsigned char d2,
    unsigned char d3,
    unsigned char d4,
    unsigned char d5,
    unsigned char d6,
    unsigned char d7)
{
    return GUID{data1, data2, data3, {d0, d1, d2, d3, d4, d5, d6, d7}};
}

PartitionRole gptRole(const GUID& type)
{
    const auto efi = makeGuid(0xC12A7328, 0xF81F, 0x11D2, 0xBA, 0x4B, 0x00, 0xA0, 0xC9, 0x3E, 0xC9, 0x3B);
    const auto msr = makeGuid(0xE3C9E316, 0x0B5C, 0x4DB8, 0x81, 0x7D, 0xF9, 0x2D, 0xF0, 0x02, 0x15, 0xAE);
    const auto basic = makeGuid(0xEBD0A0A2, 0xB9E5, 0x4433, 0x87, 0xC0, 0x68, 0xB6, 0xB7, 0x26, 0x99, 0xC7);
    const auto recovery = makeGuid(0xDE94BBA4, 0x06D1, 0x4D40, 0xA1, 0x6A, 0xBF, 0xD5, 0x01, 0x79, 0xD6, 0xAC);

    if (equalGuid(type, efi)) {
        return PartitionRole::EFI;
    }
    if (equalGuid(type, msr)) {
        return PartitionRole::MSR;
    }
    if (equalGuid(type, basic)) {
        return PartitionRole::Data;
    }
    if (equalGuid(type, recovery)) {
        return PartitionRole::Recovery;
    }

    return PartitionRole::Unknown;
}

std::string roleName(PartitionRole role)
{
    switch (role) {
    case PartitionRole::EFI:
        return "EFI";
    case PartitionRole::Recovery:
        return "Recovery";
    case PartitionRole::MSR:
        return "MSR";
    case PartitionRole::Data:
        return "Data";
    case PartitionRole::Swap:
        return "Swap";
    case PartitionRole::System:
        return "System";
    case PartitionRole::Boot:
        return "Boot";
    case PartitionRole::Reserved:
        return "Reserved";
    case PartitionRole::LinuxFilesystem:
        return "Linux filesystem";
    case PartitionRole::APFS:
        return "APFS";
    case PartitionRole::HFS:
        return "HFS+";
    case PartitionRole::LVM:
        return "LVM";
    case PartitionRole::RAID:
        return "RAID";
    case PartitionRole::Unknown:
        return "Partition";
    }

    return "Partition";
}

PartitionRole mbrRole(BYTE partitionType)
{
    switch (partitionType) {
    case 0x07:
    case 0x0B:
    case 0x0C:
        return PartitionRole::Data;
    case 0x27:
        return PartitionRole::Recovery;
    case 0xEF:
        return PartitionRole::EFI;
    case 0x82:
        return PartitionRole::Swap;
    case 0x83:
        return PartitionRole::LinuxFilesystem;
    case 0x8E:
        return PartitionRole::LVM;
    case 0xFD:
        return PartitionRole::RAID;
    default:
        return PartitionRole::Unknown;
    }
}

PartitionTableKind mapPartitionStyle(PARTITION_STYLE style)
{
    switch (style) {
    case PARTITION_STYLE_MBR:
        return PartitionTableKind::MBR;
    case PARTITION_STYLE_GPT:
        return PartitionTableKind::GPT;
    case PARTITION_STYLE_RAW:
        return PartitionTableKind::RAW;
    default:
        return PartitionTableKind::Unknown;
    }
}

DiskVolume readVolume(const std::wstring& rootPath)
{
    DiskVolume volume;
    volume.id = toUtf8(rootPath);
    volume.mountPath = volume.id;
    volume.kind = mapDriveType(GetDriveTypeW(rootPath.c_str()));

    wchar_t labelBuffer[MAX_PATH + 1] = {};
    wchar_t fileSystemBuffer[MAX_PATH + 1] = {};
    DWORD serialNumber = 0;
    DWORD maximumComponentLength = 0;
    DWORD fileSystemFlags = 0;

    if (GetVolumeInformationW(
            rootPath.c_str(),
            labelBuffer,
            static_cast<DWORD>(std::size(labelBuffer)),
            &serialNumber,
            &maximumComponentLength,
            &fileSystemFlags,
            fileSystemBuffer,
            static_cast<DWORD>(std::size(fileSystemBuffer)))) {
        volume.label = toUtf8(labelBuffer);
        volume.fileSystem = toUtf8(fileSystemBuffer);
        volume.fileSystemInfo = detail::makeObservedFileSystemInfo(volume.fileSystem);
        volume.readOnly = (fileSystemFlags & FILE_READ_ONLY_VOLUME) != 0;
    }

    if (volume.label.empty()) {
        volume.label = volume.mountPath;
    }

    ULARGE_INTEGER availableToCaller = {};
    ULARGE_INTEGER totalBytes = {};
    ULARGE_INTEGER freeBytes = {};

    if (GetDiskFreeSpaceExW(rootPath.c_str(), &availableToCaller, &totalBytes, &freeBytes)) {
        volume.space.totalBytes = totalBytes.QuadPart;
        volume.space.freeBytes = freeBytes.QuadPart;
        volume.space.availableBytes = availableToCaller.QuadPart;
    }

    return volume;
}

std::wstring volumeAccessPath(const std::wstring& rootPath)
{
    if (rootPath.size() >= 2 && rootPath[1] == L':') {
        return L"\\\\.\\" + rootPath.substr(0, 2);
    }

    return {};
}

std::optional<STORAGE_DEVICE_NUMBER> storageDeviceNumberForVolume(const std::wstring& rootPath)
{
    const auto path = volumeAccessPath(rootPath);
    if (path.empty()) {
        return std::nullopt;
    }

    HANDLE handle = CreateFileW(
        path.c_str(),
        0,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr);

    if (handle == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    STORAGE_DEVICE_NUMBER deviceNumber {};
    DWORD bytesReturned = 0;
    const BOOL ok = DeviceIoControl(
        handle,
        IOCTL_STORAGE_GET_DEVICE_NUMBER,
        nullptr,
        0,
        &deviceNumber,
        sizeof(deviceNumber),
        &bytesReturned,
        nullptr);
    CloseHandle(handle);

    if (!ok) {
        return std::nullopt;
    }

    return deviceNumber;
}

struct VolumePartitionData {
    DiskVolume volume;
    std::uint32_t diskNumber = 0;
    std::uint32_t partitionNumber = 0;
};

std::vector<VolumePartitionData> readVolumePartitionData()
{
    const DWORD bufferLength = GetLogicalDriveStringsW(0, nullptr);
    if (bufferLength == 0) {
        return {};
    }

    std::wstring buffer(static_cast<std::size_t>(bufferLength) + 1, L'\0');
    const DWORD written = GetLogicalDriveStringsW(static_cast<DWORD>(buffer.size()), buffer.data());
    if (written == 0) {
        return {};
    }

    std::vector<VolumePartitionData> volumes;
    for (const wchar_t* cursor = buffer.c_str(); *cursor != L'\0'; cursor += std::wcslen(cursor) + 1) {
        auto deviceNumber = storageDeviceNumberForVolume(cursor);
        if (!deviceNumber) {
            continue;
        }

        VolumePartitionData data;
        data.volume = readVolume(cursor);
        data.diskNumber = static_cast<std::uint32_t>(deviceNumber->DeviceNumber);
        data.partitionNumber = static_cast<std::uint32_t>(deviceNumber->PartitionNumber);
        volumes.push_back(data);
    }

    return volumes;
}

HANDLE openPhysicalDrive(std::uint32_t diskNumber)
{
    const std::wstring path = L"\\\\.\\PhysicalDrive" + std::to_wstring(diskNumber);
    return CreateFileW(
        path.c_str(),
        0,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr);
}

void fillPhysicalDriveProperties(HANDLE handle, PhysicalDiskInfo& info)
{
    STORAGE_PROPERTY_QUERY query {};
    query.PropertyId = StorageDeviceProperty;
    query.QueryType = PropertyStandardQuery;

    std::vector<unsigned char> buffer(4096);
    DWORD bytesReturned = 0;
    if (!DeviceIoControl(
            handle,
            IOCTL_STORAGE_QUERY_PROPERTY,
            &query,
            sizeof(query),
            buffer.data(),
            static_cast<DWORD>(buffer.size()),
            &bytesReturned,
            nullptr)) {
        return;
    }

    const auto* descriptor = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(buffer.data());
    info.interfaceName = busTypeName(descriptor->BusType);
    info.kind = mapBusType(descriptor->BusType);
    info.removable = descriptor->RemovableMedia != FALSE;
    info.model = readDescriptorString(buffer, descriptor->ProductIdOffset);
    info.serialNumber = readDescriptorString(buffer, descriptor->SerialNumberOffset);
    info.firmwareRevision = readDescriptorString(buffer, descriptor->ProductRevisionOffset);
}

void fillPhysicalDriveGeometry(HANDLE handle, PhysicalDiskInfo& info)
{
    std::vector<unsigned char> buffer(1024);
    DWORD bytesReturned = 0;
    if (DeviceIoControl(
            handle,
            IOCTL_DISK_GET_DRIVE_GEOMETRY_EX,
            nullptr,
            0,
            buffer.data(),
            static_cast<DWORD>(buffer.size()),
            &bytesReturned,
            nullptr)) {
        const auto* geometry = reinterpret_cast<const DISK_GEOMETRY_EX*>(buffer.data());
        info.sizeBytes = static_cast<std::uint64_t>(geometry->DiskSize.QuadPart);
        info.sectorSizeBytes = geometry->Geometry.BytesPerSector;
        info.physicalSectorSizeBytes = geometry->Geometry.BytesPerSector;
    }
}

std::vector<ByteRange> findUnallocatedRanges(
    std::uint64_t diskSize,
    std::vector<ByteRange> allocatedRanges)
{
    std::vector<ByteRange> unallocated;
    std::sort(allocatedRanges.begin(), allocatedRanges.end(), [](const ByteRange& left, const ByteRange& right) {
        return left.offsetBytes < right.offsetBytes;
    });

    std::uint64_t cursor = 0;
    for (const auto& range : allocatedRanges) {
        if (range.sizeBytes == 0) {
            continue;
        }

        if (range.offsetBytes > cursor) {
            unallocated.push_back(ByteRange{cursor, range.offsetBytes - cursor});
        }

        const auto end = range.offsetBytes + range.sizeBytes;
        if (end > cursor) {
            cursor = end;
        }
    }

    if (diskSize > cursor) {
        unallocated.push_back(ByteRange{cursor, diskSize - cursor});
    }

    return unallocated;
}

void fillDriveLayout(
    HANDLE handle,
    PhysicalDisk& disk,
    const std::map<std::uint32_t, DiskVolume>& volumesByPartition)
{
    std::vector<unsigned char> buffer(
        sizeof(DRIVE_LAYOUT_INFORMATION_EX) + sizeof(PARTITION_INFORMATION_EX) * 128);
    DWORD bytesReturned = 0;

    if (!DeviceIoControl(
            handle,
            IOCTL_DISK_GET_DRIVE_LAYOUT_EX,
            nullptr,
            0,
            buffer.data(),
            static_cast<DWORD>(buffer.size()),
            &bytesReturned,
            nullptr)) {
        return;
    }

    const auto* layout = reinterpret_cast<const DRIVE_LAYOUT_INFORMATION_EX*>(buffer.data());
    disk.info.partitionTable = mapPartitionStyle(static_cast<PARTITION_STYLE>(layout->PartitionStyle));

    std::vector<ByteRange> allocatedRanges;
    for (DWORD index = 0; index < layout->PartitionCount; ++index) {
        const auto& raw = layout->PartitionEntry[index];
        if (raw.PartitionStyle == PARTITION_STYLE_RAW || raw.PartitionLength.QuadPart <= 0) {
            continue;
        }

        PartitionInfo partition;
        partition.diskId = disk.info.id;
        partition.id = disk.info.id + "/partition/" + std::to_string(raw.PartitionNumber);
        partition.displayName = "Partition " + std::to_string(raw.PartitionNumber);
        partition.range.offsetBytes = static_cast<std::uint64_t>(raw.StartingOffset.QuadPart);
        partition.range.sizeBytes = static_cast<std::uint64_t>(raw.PartitionLength.QuadPart);
        partition.alignedForSsd = partition.range.offsetBytes % (1024ULL * 1024ULL) == 0;
        partition.status = PartitionStatus::Healthy;

        if (raw.PartitionStyle == PARTITION_STYLE_GPT) {
            partition.role = gptRole(raw.Gpt.PartitionType);
            partition.typeName = roleName(partition.role);
            partition.label = toUtf8(raw.Gpt.Name);
        } else if (raw.PartitionStyle == PARTITION_STYLE_MBR) {
            partition.role = mbrRole(raw.Mbr.PartitionType);
            partition.typeName = roleName(partition.role);
            partition.active = raw.Mbr.BootIndicator != FALSE;
        }

        const auto volume = volumesByPartition.find(raw.PartitionNumber);
        if (volume != volumesByPartition.end()) {
            partition.label = volume->second.label;
            partition.mountPath = volume->second.mountPath;
            partition.fileSystem = volume->second.fileSystem;
            partition.fileSystemInfo = volume->second.fileSystemInfo;
            partition.availableBytes = static_cast<std::uint64_t>(volume->second.space.availableBytes);
            partition.freeBytes = static_cast<std::uint64_t>(volume->second.space.freeBytes);
            partition.readOnly = volume->second.readOnly;
            if (partition.mountPath.size() >= 2 && partition.mountPath[1] == ':') {
                partition.driveLetter = partition.mountPath.substr(0, 1);
            }
        }

        if (partition.role == PartitionRole::EFI) {
            partition.status = PartitionStatus::System;
            partition.system = true;
        } else if (partition.role == PartitionRole::Recovery) {
            partition.status = PartitionStatus::Recovery;
        } else if (partition.readOnly) {
            partition.status = PartitionStatus::ReadOnly;
        }

        allocatedRanges.push_back(partition.range);
        disk.partitions.push_back(partition);
    }

    disk.unallocatedRanges = findUnallocatedRanges(disk.info.sizeBytes, allocatedRanges);
}

class WindowsDiskService final : public IDiskService {
public:
    std::vector<DiskVolume> listVolumes() const override
    {
        const DWORD bufferLength = GetLogicalDriveStringsW(0, nullptr);
        if (bufferLength == 0) {
            return {};
        }

        std::wstring buffer(static_cast<std::size_t>(bufferLength) + 1, L'\0');
        const DWORD written = GetLogicalDriveStringsW(static_cast<DWORD>(buffer.size()), buffer.data());
        if (written == 0) {
            return {};
        }

        std::vector<DiskVolume> volumes;
        for (const wchar_t* cursor = buffer.c_str(); *cursor != L'\0';
             cursor += std::wcslen(cursor) + 1) {
            volumes.push_back(readVolume(cursor));
        }

        return volumes;
    }

    std::vector<PhysicalDisk> listPhysicalDisks() const override
    {
        const auto volumeData = readVolumePartitionData();
        std::map<std::uint32_t, std::map<std::uint32_t, DiskVolume>> volumesByDisk;
        std::set<std::uint32_t> diskNumbers;
        for (const auto& data : volumeData) {
            volumesByDisk[data.diskNumber][data.partitionNumber] = data.volume;
            diskNumbers.insert(data.diskNumber);
        }

        for (std::uint32_t diskNumber = 0; diskNumber < 32; ++diskNumber) {
            HANDLE handle = openPhysicalDrive(diskNumber);
            if (handle == INVALID_HANDLE_VALUE) {
                continue;
            }

            diskNumbers.insert(diskNumber);
            CloseHandle(handle);
        }

        std::vector<PhysicalDisk> disks;
        for (const auto diskNumber : diskNumbers) {
            HANDLE handle = openPhysicalDrive(diskNumber);
            if (handle == INVALID_HANDLE_VALUE) {
                continue;
            }

            PhysicalDisk disk;
            disk.info.id = "physical:" + std::to_string(diskNumber);
            disk.info.devicePath = "\\\\.\\PhysicalDrive" + std::to_string(diskNumber);
            disk.info.displayName = "PhysicalDrive" + std::to_string(diskNumber);
            disk.info.smart.health = SmartHealth::Unknown;
            disk.info.smart.summary = "SMART status requires a dedicated backend and is not queried yet.";

            fillPhysicalDriveProperties(handle, disk.info);
            fillPhysicalDriveGeometry(handle, disk.info);

            const auto diskVolumes = volumesByDisk.find(diskNumber);
            static const std::map<std::uint32_t, DiskVolume> emptyVolumes;
            fillDriveLayout(
                handle,
                disk,
                diskVolumes == volumesByDisk.end() ? emptyVolumes : diskVolumes->second);

            if (!disk.info.model.empty()) {
                disk.info.displayName = disk.info.model;
            }

            disks.push_back(std::move(disk));
            CloseHandle(handle);
        }

        std::sort(disks.begin(), disks.end(), [](const PhysicalDisk& left, const PhysicalDisk& right) {
            return left.info.id < right.info.id;
        });

        return disks;
    }

    DiskServiceCapabilities capabilities() const override
    {
        DiskServiceCapabilities capabilities;
        capabilities.platformName = "windows";
        capabilities.requiresElevationForMutations = true;
        capabilities.canDetectSystemPartitions = true;
        capabilities.canDetectEncryption = false;
        capabilities.canReadSmart = false;
        capabilities.fileSystems = detail::commonWindowsFileSystems();
        capabilities.operations = {
            detail::makeOperationCapability(DiskOperationKind::CreatePartition, OperationSupport::Supported, "Supported through DiskPart."),
            detail::makeOperationCapability(DiskOperationKind::DeletePartition, OperationSupport::Supported, "Supported through DiskPart."),
            detail::makeOperationCapability(DiskOperationKind::FormatPartition, OperationSupport::Supported, "Supports NTFS, FAT32 and exFAT where Windows allows it."),
            detail::makeOperationCapability(DiskOperationKind::ChangeDriveLetter, OperationSupport::Supported, "Supported through DiskPart."),
            detail::makeOperationCapability(DiskOperationKind::RenameVolume, OperationSupport::Supported, "Supported through WinAPI."),
            detail::makeOperationCapability(DiskOperationKind::ShrinkPartition, OperationSupport::Supported, "Supported through DiskPart."),
            detail::makeOperationCapability(DiskOperationKind::ExtendPartition, OperationSupport::Supported, "Supported through DiskPart."),
            detail::makeOperationCapability(DiskOperationKind::SetActivePartition, OperationSupport::Supported, "Supported on applicable MBR partitions."),
            detail::makeOperationCapability(DiskOperationKind::CheckFileSystem, OperationSupport::Supported, "Supported through chkdsk."),
            detail::makeOperationCapability(DiskOperationKind::BackupPartitionTable, OperationSupport::Supported, "Captures DiskPart layout output."),
            detail::makeOperationCapability(DiskOperationKind::CloneDisk, OperationSupport::RequiresExternalTool, "Requires a dedicated clone engine."),
            detail::makeOperationCapability(DiskOperationKind::CheckBadSectors, OperationSupport::RequiresExternalTool, "Requires a dedicated diagnostics engine."),
            detail::makeOperationCapability(DiskOperationKind::SecureEraseDisk, OperationSupport::RequiresExternalTool, "Requires a dedicated wipe engine."),
        };
        return capabilities;
    }

    std::optional<DiskVolume> volumeByMountPath(std::string_view mountPath) const override
    {
        return detail::findVolumeByMountPath(listVolumes(), mountPath);
    }

    OperationValidation validateOperation(const DiskOperationRequest& request) const override
    {
        OperationValidation validation;
        validation.risk = detail::operationRisk(request.kind);
        validation.title = detail::operationName(request.kind);
        validation.summary = "Ready.";
        validation.support = OperationSupport::Supported;
        validation.canQueue = true;
        validation.canApply = true;

        const auto disks = listPhysicalDisks();
        validation.preview.before = disks;
        validation.preview.notes.push_back("Detailed after-layout preview will be generated by the operation engine.");
        auto targetPartition = findPartitionById(disks, request.targetPartitionId);
        auto diskId = request.targetDiskId.empty() && request.targetPartitionId.empty()
            ? std::optional<std::string>{}
            : (request.targetDiskId.empty() ? diskIdFromPartitionId(request.targetPartitionId)
                                            : std::optional<std::string>{request.targetDiskId});
        auto targetDisk = diskId ? findDiskById(disks, *diskId) : std::nullopt;

        switch (request.kind) {
        case DiskOperationKind::RenameVolume:
        case DiskOperationKind::ChangeDriveLetter:
        case DiskOperationKind::FormatPartition:
        case DiskOperationKind::DeletePartition:
        case DiskOperationKind::ShrinkPartition:
        case DiskOperationKind::ExtendPartition:
        case DiskOperationKind::SetActivePartition:
        case DiskOperationKind::CheckFileSystem:
            if (!targetPartition) {
                validation.support = OperationSupport::BlockedBySafety;
                validation.summary = "Select a partition.";
            } else if (isProtectedPartition(*targetPartition) && !request.force) {
                validation.support = OperationSupport::BlockedBySafety;
                validation.summary = "Protected partition.";
                validation.warnings.push_back("System, boot, recovery, MSR, EFI and read-only partitions are protected.");
            }
            break;
        case DiskOperationKind::CreatePartition:
        case DiskOperationKind::ConvertPartitionTable:
        case DiskOperationKind::BackupPartitionTable:
            if (!targetDisk) {
                validation.support = OperationSupport::BlockedBySafety;
                validation.summary = "Select a disk.";
            }
            break;
        case DiskOperationKind::ResizePartition:
        case DiskOperationKind::MovePartition:
        case DiskOperationKind::MergePartitions:
        case DiskOperationKind::SplitPartition:
        case DiskOperationKind::ClonePartition:
        case DiskOperationKind::CloneDisk:
        case DiskOperationKind::MigrateOperatingSystem:
        case DiskOperationKind::CreateBootableUsb:
        case DiskOperationKind::RecoverDeletedPartitions:
        case DiskOperationKind::WorkWithRaidLvmDynamicDisk:
        case DiskOperationKind::SecureEraseDisk:
        case DiskOperationKind::ConvertFileSystem:
        case DiskOperationKind::AttachVirtualDisk:
        case DiskOperationKind::DetachVirtualDisk:
        case DiskOperationKind::CheckBadSectors:
            validation = detail::makeUnsupportedValidation(request);
            validation.support = OperationSupport::RequiresExternalTool;
            validation.summary = "Requires a dedicated engine.";
            break;
        }

        if (validation.support == OperationSupport::BlockedBySafety
            || validation.support == OperationSupport::Unsupported
            || validation.support == OperationSupport::RequiresExternalTool) {
            validation.canQueue = false;
            validation.canApply = false;
        }

        if (validation.risk == OperationRisk::Destructive || validation.risk == OperationRisk::Critical) {
            validation.warnings.push_back("This action can destroy data.");
        }

        return validation;
    }

    OperationResult executeOperation(const DiskOperationRequest& request) override
    {
        const auto validation = validateOperation(request);
        if (!validation.canApply) {
            OperationResult result;
            result.success = false;
            result.message = validation.summary;
            result.logLines = validation.warnings;
            return result;
        }

        const auto diskId = request.targetDiskId.empty() ? diskIdFromPartitionId(request.targetPartitionId)
                                                        : std::optional<std::string>{request.targetDiskId};
        const auto diskNumber = diskId ? parseDiskNumber(*diskId) : std::nullopt;
        const auto partitionNumber = parsePartitionNumber(request.targetPartitionId);

        switch (request.kind) {
        case DiskOperationKind::RenameVolume: {
            const auto partition = findPartitionById(listPhysicalDisks(), request.targetPartitionId);
            if (!partition || partition->mountPath.empty()) {
                return OperationResult{false, false, "Partition has no mount path.", {}};
            }

            const auto ok = SetVolumeLabelW(toWide(partition->mountPath).c_str(), toWide(request.label).c_str());
            return OperationResult{ok != FALSE, ok != FALSE, ok ? "Volume renamed." : "Rename failed.", {}};
        }
        case DiskOperationKind::ChangeDriveLetter:
            if (!diskNumber || !partitionNumber) {
                return OperationResult{false, false, "Invalid target partition.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "select partition " + std::to_string(*partitionNumber),
                request.driveLetter.empty() ? "remove" : "assign letter=" + request.driveLetter,
            });
        case DiskOperationKind::FormatPartition:
            if (!diskNumber || !partitionNumber) {
                return OperationResult{false, false, "Invalid target partition.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "select partition " + std::to_string(*partitionNumber),
                "format fs=" + (request.fileSystem.empty() ? std::string("ntfs") : request.fileSystem)
                    + (request.quickFormat ? " quick" : "")
                    + (request.label.empty() ? "" : " label=" + quoteDiskPartValue(request.label))
                    + (request.clusterSizeBytes == 0 ? "" : " unit=" + std::to_string(request.clusterSizeBytes)),
            });
        case DiskOperationKind::DeletePartition:
            if (!diskNumber || !partitionNumber) {
                return OperationResult{false, false, "Invalid target partition.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "select partition " + std::to_string(*partitionNumber),
                "delete partition override",
            });
        case DiskOperationKind::CreatePartition:
            if (!diskNumber) {
                return OperationResult{false, false, "Invalid target disk.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "create partition primary"
                    + (request.sizeBytes == 0 ? std::string() : " size=" + std::to_string(bytesToMegabytes(request.sizeBytes))),
                request.fileSystem.empty()
                    ? "rem"
                    : "format fs=" + request.fileSystem + (request.quickFormat ? " quick" : "")
                        + (request.label.empty() ? "" : " label=" + quoteDiskPartValue(request.label)),
                request.driveLetter.empty() ? "rem" : "assign letter=" + request.driveLetter,
            });
        case DiskOperationKind::ShrinkPartition:
            if (!diskNumber || !partitionNumber) {
                return OperationResult{false, false, "Invalid target partition.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "select partition " + std::to_string(*partitionNumber),
                "shrink desired=" + std::to_string(bytesToMegabytes(request.sizeBytes)),
            });
        case DiskOperationKind::ExtendPartition:
            if (!diskNumber || !partitionNumber) {
                return OperationResult{false, false, "Invalid target partition.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "select partition " + std::to_string(*partitionNumber),
                request.sizeBytes == 0 ? "extend" : "extend size=" + std::to_string(bytesToMegabytes(request.sizeBytes)),
            });
        case DiskOperationKind::SetActivePartition:
            if (!diskNumber || !partitionNumber) {
                return OperationResult{false, false, "Invalid target partition.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "select partition " + std::to_string(*partitionNumber),
                "active",
            });
        case DiskOperationKind::ConvertPartitionTable:
            if (!diskNumber) {
                return OperationResult{false, false, "Invalid target disk.", {}};
            }
            return runDiskPartScript({
                "select disk " + std::to_string(*diskNumber),
                "convert gpt",
            });
        case DiskOperationKind::CheckFileSystem: {
            const auto partition = findPartitionById(listPhysicalDisks(), request.targetPartitionId);
            if (!partition || partition->driveLetter.empty()) {
                return OperationResult{false, false, "Partition has no drive letter.", {}};
            }

            const auto command = L"chkdsk " + toWide(partition->driveLetter) + L":";
            const auto commandResult = runCommand(command);
            OperationResult result;
            result.success = commandResult.exitCode == 0 || commandResult.exitCode == 1;
            result.changedDiskLayout = false;
            result.message = result.success ? "File system check completed." : "File system check failed.";
            result.logLines.push_back(commandResult.output);
            return result;
        }
        case DiskOperationKind::BackupPartitionTable:
            return runDiskPartScript({
                "select disk " + std::to_string(diskNumber.value_or(0)),
                "detail disk",
                "list partition",
                "list volume",
            });
        default:
            return detail::makeUnsupportedResult(request);
        }
    }
};

} // namespace

namespace detail {

std::unique_ptr<IDiskService> createPlatformDiskService()
{
    return std::make_unique<WindowsDiskService>();
}

} // namespace detail
} // namespace spacee::disk
