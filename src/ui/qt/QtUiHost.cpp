#include "QtUiHost.hpp"

#include <QtCore/QCoreApplication>
#include <QtCore/QString>
#include <QtCore/QTimer>
#include <QtGui/QFontMetrics>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace spacee::ui {
namespace {

QString toQString(const std::string& value)
{
    return QString::fromUtf8(value.data(), static_cast<int>(value.size()));
}

QString toCssColor(Color color)
{
    return QString("rgb(%1, %2, %3)").arg(color.r).arg(color.g).arg(color.b);
}

QString formatBytes(std::uintmax_t bytes)
{
    constexpr const char* units[] = {"B", "KB", "MB", "GB", "TB", "PB"};
    auto value = static_cast<double>(bytes);
    auto unitIndex = std::size_t{0};

    while (value >= 1024.0 && unitIndex + 1 < std::size(units)) {
        value /= 1024.0;
        ++unitIndex;
    }

    const int precision = value >= 10.0 ? 1 : 2;
    return QString("%1 %2").arg(value, 0, 'f', precision).arg(units[unitIndex]);
}

QString volumeKindName(VolumeViewKind kind)
{
    switch (kind) {
    case VolumeViewKind::Fixed:
        return "Fixed";
    case VolumeViewKind::Removable:
        return "Removable";
    case VolumeViewKind::Network:
        return "Network";
    case VolumeViewKind::Optical:
        return "Optical";
    case VolumeViewKind::RamDisk:
        return "RAM";
    case VolumeViewKind::Unknown:
        return "Volume";
    }

    return "Volume";
}

QString diskKindName(DiskViewKind kind)
{
    switch (kind) {
    case DiskViewKind::HDD:
        return "HDD";
    case DiskViewKind::SSD:
        return "SSD";
    case DiskViewKind::USB:
        return "USB";
    case DiskViewKind::NVMe:
        return "NVMe";
    case DiskViewKind::SDCard:
        return "SD";
    case DiskViewKind::VirtualDisk:
        return "Virtual";
    case DiskViewKind::Optical:
        return "Optical";
    case DiskViewKind::Unknown:
        return "Disk";
    }

    return "Disk";
}

QString statusName(PartitionViewStatus status)
{
    switch (status) {
    case PartitionViewStatus::Healthy:
        return "healthy";
    case PartitionViewStatus::Unallocated:
        return "unallocated";
    case PartitionViewStatus::System:
        return "system";
    case PartitionViewStatus::Boot:
        return "boot";
    case PartitionViewStatus::Recovery:
        return "recovery";
    case PartitionViewStatus::Offline:
        return "offline";
    case PartitionViewStatus::InUse:
        return "in use";
    case PartitionViewStatus::ReadOnly:
        return "read only";
    case PartitionViewStatus::Unknown:
        return "unknown";
    }

    return "unknown";
}

QString roleName(PartitionViewRole role)
{
    switch (role) {
    case PartitionViewRole::EFI:
        return "EFI";
    case PartitionViewRole::Recovery:
        return "Recovery";
    case PartitionViewRole::MSR:
        return "MSR";
    case PartitionViewRole::Data:
        return "Data";
    case PartitionViewRole::Swap:
        return "Swap";
    case PartitionViewRole::System:
        return "System";
    case PartitionViewRole::Boot:
        return "Boot";
    case PartitionViewRole::Reserved:
        return "Reserved";
    case PartitionViewRole::LinuxFilesystem:
        return "Linux FS";
    case PartitionViewRole::APFS:
        return "APFS";
    case PartitionViewRole::HFS:
        return "HFS+";
    case PartitionViewRole::LVM:
        return "LVM";
    case PartitionViewRole::RAID:
        return "RAID";
    case PartitionViewRole::Unknown:
        return "Unknown";
    }

    return "Unknown";
}

QString encryptionName(EncryptionViewKind encryption)
{
    switch (encryption) {
    case EncryptionViewKind::None:
        return "not encrypted";
    case EncryptionViewKind::BitLocker:
        return "BitLocker";
    case EncryptionViewKind::LUKS:
        return "LUKS";
    case EncryptionViewKind::FileVault:
        return "FileVault";
    case EncryptionViewKind::APFSEncrypted:
        return "APFS encrypted";
    case EncryptionViewKind::Unknown:
        return "unknown encryption";
    }

    return "unknown encryption";
}

QString smartHealthName(SmartViewHealth health)
{
    switch (health) {
    case SmartViewHealth::Healthy:
        return "healthy";
    case SmartViewHealth::Warning:
        return "warning";
    case SmartViewHealth::Critical:
        return "critical";
    case SmartViewHealth::Unsupported:
        return "unsupported";
    case SmartViewHealth::Unknown:
        return "unknown";
    }

    return "unknown";
}

QString riskName(OperationViewRisk risk)
{
    switch (risk) {
    case OperationViewRisk::ReadOnly:
        return "view only";
    case OperationViewRisk::Low:
        return "low risk";
    case OperationViewRisk::Destructive:
        return "destructive";
    case OperationViewRisk::Critical:
        return "critical";
    }

    return "risk";
}

int usedPercent(const VolumeViewModel& volume)
{
    if (volume.totalBytes == 0) {
        return 0;
    }

    const auto usedBytes = volume.totalBytes > volume.availableBytes
        ? volume.totalBytes - volume.availableBytes
        : std::uintmax_t{0};
    const auto percent = (static_cast<long double>(usedBytes) * 100.0L)
        / static_cast<long double>(volume.totalBytes);

    return std::clamp(static_cast<int>(std::round(percent)), 0, 100);
}

class SpaceeWindow final : public QMainWindow {
public:
    explicit SpaceeWindow(WindowOptions options, QWidget* parent = nullptr)
        : QMainWindow(parent)
        , options_(std::move(options))
    {
        setWindowTitle(toQString(options_.title));
        resize(options_.width, options_.height);
        setMinimumSize(860, 560);

        auto* central = new QWidget(this);
        central->setObjectName("central");
        setCentralWidget(central);

        auto* rootLayout = new QVBoxLayout(central);
        rootLayout->setContentsMargins(32, 28, 32, 28);
        rootLayout->setSpacing(22);

        auto* headerLayout = new QHBoxLayout();
        headerLayout->setContentsMargins(0, 0, 0, 0);
        headerLayout->setSpacing(16);

        auto* titleLayout = new QVBoxLayout();
        titleLayout->setContentsMargins(0, 0, 0, 0);
        titleLayout->setSpacing(4);

        auto* titleLabel = new QLabel("Spacee", central);
        titleLabel->setObjectName("titleLabel");

        auto* subtitleLabel = new QLabel("Disk spaces overview", central);
        subtitleLabel->setObjectName("subtitleLabel");

        titleLayout->addWidget(titleLabel);
        titleLayout->addWidget(subtitleLabel);

        refreshButton_ = new QPushButton("Refresh", central);
        refreshButton_->setObjectName("refreshButton");
        refreshButton_->setCursor(Qt::PointingHandCursor);
        refreshButton_->setMinimumHeight(40);

        readOnlyButton_ = new QPushButton("View only: on", central);
        readOnlyButton_->setObjectName("secondaryButton");
        readOnlyButton_->setCursor(Qt::PointingHandCursor);
        readOnlyButton_->setMinimumHeight(40);

        applyButton_ = new QPushButton("Apply", central);
        applyButton_->setObjectName("dangerButton");
        applyButton_->setCursor(Qt::PointingHandCursor);
        applyButton_->setMinimumHeight(40);

        clearButton_ = new QPushButton("Clear", central);
        clearButton_->setObjectName("secondaryButton");
        clearButton_->setCursor(Qt::PointingHandCursor);
        clearButton_->setMinimumHeight(40);

        headerLayout->addLayout(titleLayout);
        headerLayout->addStretch(1);
        headerLayout->addWidget(readOnlyButton_);
        headerLayout->addWidget(refreshButton_);
        headerLayout->addWidget(applyButton_);
        headerLayout->addWidget(clearButton_);

        summaryLabel_ = new QLabel("Ready", central);
        summaryLabel_->setObjectName("summaryLabel");

        statusLabel_ = new QLabel(central);
        statusLabel_->setObjectName("statusLabel");
        statusLabel_->setVisible(false);

        scrollArea_ = new QScrollArea(central);
        scrollArea_->setObjectName("volumeScrollArea");
        scrollArea_->setWidgetResizable(true);
        scrollArea_->setFrameShape(QFrame::NoFrame);

        listContainer_ = new QWidget(scrollArea_);
        listContainer_->setObjectName("listContainer");

        listLayout_ = new QVBoxLayout(listContainer_);
        listLayout_->setContentsMargins(0, 0, 0, 0);
        listLayout_->setSpacing(12);

        scrollArea_->setWidget(listContainer_);

        rootLayout->addLayout(headerLayout);
        rootLayout->addWidget(summaryLabel_);
        rootLayout->addWidget(statusLabel_);
        rootLayout->addWidget(scrollArea_, 1);

        connect(refreshButton_, &QPushButton::clicked, this, [this]() {
            trigger(UiCommand::RefreshVolumes);
        });
        connect(applyButton_, &QPushButton::clicked, this, [this]() {
            trigger(UiCommand::ApplyOperations);
        });
        connect(clearButton_, &QPushButton::clicked, this, [this]() {
            trigger(UiCommand::ClearOperations);
        });
        connect(readOnlyButton_, &QPushButton::clicked, this, [this]() {
            trigger(UiCommand::ToggleReadOnlyMode);
        });

        applyStyle();
    }

    void setCommandHandler(UiCommandHandler handler)
    {
        handler_ = std::move(handler);
    }

    void requestRefresh()
    {
        trigger(UiCommand::RefreshVolumes);
    }

    void displayVolumes(const std::vector<VolumeViewModel>& volumes)
    {
        clearVolumes();

        auto totalBytes = std::uintmax_t{0};
        auto availableBytes = std::uintmax_t{0};
        for (const auto& volume : volumes) {
            totalBytes += volume.totalBytes;
            availableBytes += volume.availableBytes;
        }

        if (volumes.empty()) {
            summaryLabel_->setText("No volumes detected");
            auto* emptyLabel = new QLabel("No disk spaces are available yet.", listContainer_);
            emptyLabel->setObjectName("emptyLabel");
            emptyLabel->setAlignment(Qt::AlignCenter);
            emptyLabel->setMinimumHeight(220);
            listLayout_->addWidget(emptyLabel);
            listLayout_->addStretch(1);
            return;
        }

        summaryLabel_->setText(
            QString("%1 volumes - %2 available of %3")
                .arg(QString::number(static_cast<qulonglong>(volumes.size())))
                .arg(formatBytes(availableBytes))
                .arg(formatBytes(totalBytes)));

        for (const auto& volume : volumes) {
            listLayout_->addWidget(createVolumeCard(volume));
        }

        listLayout_->addStretch(1);
    }

    void displayDisks(const std::vector<DiskViewModel>& disks)
    {
        currentDisks_ = disks;
        clearVolumes();

        auto totalBytes = std::uint64_t{0};
        auto unallocatedBytes = std::uint64_t{0};
        auto partitionCount = std::size_t{0};
        for (const auto& disk : disks) {
            totalBytes += disk.sizeBytes;
            partitionCount += disk.partitions.size();
            for (const auto& range : disk.unallocatedRanges) {
                unallocatedBytes += range.sizeBytes;
            }
        }

        summaryLabel_->setText(
            QString("%1 disks - %2 partitions - %3 total - %4 unallocated")
                .arg(QString::number(static_cast<qulonglong>(disks.size())))
                .arg(QString::number(static_cast<qulonglong>(partitionCount)))
                .arg(formatBytes(totalBytes))
                .arg(formatBytes(unallocatedBytes)));

        if (disks.empty()) {
            auto* emptyLabel = new QLabel("No physical disks are available.", listContainer_);
            emptyLabel->setObjectName("emptyLabel");
            emptyLabel->setAlignment(Qt::AlignCenter);
            emptyLabel->setMinimumHeight(220);
            listLayout_->addWidget(emptyLabel);
            listLayout_->addStretch(1);
            return;
        }

        for (const auto& disk : disks) {
            listLayout_->addWidget(createDiskCard(disk));
        }

        if (!operations_.empty()) {
            listLayout_->addWidget(createOperationsPanel());
        }

        listLayout_->addStretch(1);
    }

    void displayOperations(std::vector<OperationViewModel> operations)
    {
        operations_ = std::move(operations);
        if (!currentDisks_.empty()) {
            displayDisks(currentDisks_);
        }
    }

    void displayCatalog(std::vector<OperationCatalogItemViewModel> catalog)
    {
        catalog_ = std::move(catalog);
        if (!currentDisks_.empty()) {
            displayDisks(currentDisks_);
        }
    }

    void setReadOnlyMode(bool enabled)
    {
        readOnlyMode_ = enabled;
        if (readOnlyButton_) {
            readOnlyButton_->setText(enabled ? "View only: on" : "View only: off");
        }
    }

    void showMessage(const UiMessage& message)
    {
        statusLabel_->setVisible(true);
        statusLabel_->setText(QString("%1: %2")
                                  .arg(toQString(message.title))
                                  .arg(toQString(message.body)));

        if (message.kind == MessageKind::Error) {
            QMessageBox::critical(this, toQString(message.title), toQString(message.body));
        }
    }

private:
    QWidget* createVolumeCard(const VolumeViewModel& volume)
    {
        auto* card = new QWidget(listContainer_);
        card->setObjectName("volumeCard");
        card->setMinimumHeight(132);

        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->setSpacing(10);

        auto* topLayout = new QHBoxLayout();
        topLayout->setContentsMargins(0, 0, 0, 0);
        topLayout->setSpacing(10);

        auto* titleLayout = new QVBoxLayout();
        titleLayout->setContentsMargins(0, 0, 0, 0);
        titleLayout->setSpacing(3);

        const auto title = volume.label.empty() ? volume.mountPath : volume.label;
        auto* nameLabel = new QLabel(toQString(title), card);
        nameLabel->setObjectName("volumeNameLabel");

        const auto path = volume.fileSystem.empty()
            ? toQString(volume.mountPath)
            : QString("%1 - %2").arg(toQString(volume.mountPath)).arg(toQString(volume.fileSystem));
        auto* pathLabel = new QLabel(path, card);
        pathLabel->setObjectName("volumePathLabel");
        pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

        titleLayout->addWidget(nameLabel);
        titleLayout->addWidget(pathLabel);

        auto* kindLabel = new QLabel(volumeKindName(volume.kind), card);
        kindLabel->setObjectName("pillLabel");
        kindLabel->setAlignment(Qt::AlignCenter);

        topLayout->addLayout(titleLayout, 1);
        topLayout->addWidget(kindLabel);

        if (volume.readOnly) {
            auto* readOnlyLabel = new QLabel("Read only", card);
            readOnlyLabel->setObjectName("pillLabel");
            readOnlyLabel->setAlignment(Qt::AlignCenter);
            topLayout->addWidget(readOnlyLabel);
        }

        auto* progressBar = new QProgressBar(card);
        progressBar->setObjectName("usageProgressBar");
        progressBar->setRange(0, 100);
        progressBar->setValue(usedPercent(volume));
        progressBar->setTextVisible(false);
        progressBar->setFixedHeight(8);

        auto* statsLayout = new QHBoxLayout();
        statsLayout->setContentsMargins(0, 0, 0, 0);
        statsLayout->setSpacing(14);

        const auto used = volume.totalBytes > volume.availableBytes
            ? volume.totalBytes - volume.availableBytes
            : std::uintmax_t{0};

        auto* availableLabel = new QLabel(QString("%1 available").arg(formatBytes(volume.availableBytes)), card);
        auto* usedLabel = new QLabel(QString("%1 used").arg(formatBytes(used)), card);
        auto* totalLabel = new QLabel(QString("%1 total").arg(formatBytes(volume.totalBytes)), card);
        availableLabel->setObjectName("metricLabel");
        usedLabel->setObjectName("metricLabel");
        totalLabel->setObjectName("metricLabel");

        statsLayout->addWidget(availableLabel);
        statsLayout->addWidget(usedLabel);
        statsLayout->addStretch(1);
        statsLayout->addWidget(totalLabel);

        layout->addLayout(topLayout);
        layout->addWidget(progressBar);
        layout->addLayout(statsLayout);

        return card;
    }

    QWidget* createDiskCard(const DiskViewModel& disk)
    {
        auto* card = new QWidget(listContainer_);
        card->setObjectName("volumeCard");
        card->setMinimumHeight(190);

        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->setSpacing(12);

        auto* topLayout = new QHBoxLayout();
        topLayout->setContentsMargins(0, 0, 0, 0);
        topLayout->setSpacing(10);

        auto* titleLayout = new QVBoxLayout();
        titleLayout->setContentsMargins(0, 0, 0, 0);
        titleLayout->setSpacing(3);

        auto* nameLabel = new QLabel(toQString(disk.displayName.empty() ? disk.devicePath : disk.displayName), card);
        nameLabel->setObjectName("volumeNameLabel");

        const auto subtitle = QString("%1 - %2 - %3")
                                  .arg(toQString(disk.devicePath))
                                  .arg(toQString(disk.partitionTable))
                                  .arg(formatBytes(disk.sizeBytes));
        auto* pathLabel = new QLabel(subtitle, card);
        pathLabel->setObjectName("volumePathLabel");
        pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

        titleLayout->addWidget(nameLabel);
        titleLayout->addWidget(pathLabel);

        const auto kindText = diskKindName(disk.kind);
        auto* kindLabel = new QLabel(kindText, card);
        kindLabel->setObjectName("pillLabel");
        kindLabel->setAlignment(Qt::AlignCenter);

        topLayout->addLayout(titleLayout, 1);
        topLayout->addWidget(kindLabel);

        const auto interfaceText = toQString(disk.interfaceName.empty() ? "Unknown" : disk.interfaceName);
        if (!interfaceText.isEmpty()
            && interfaceText.compare(kindText, Qt::CaseInsensitive) != 0
            && interfaceText.compare(QStringLiteral("Unknown"), Qt::CaseInsensitive) != 0) {
            auto* interfaceLabel = new QLabel(interfaceText, card);
            interfaceLabel->setObjectName("pillLabel");
            interfaceLabel->setAlignment(Qt::AlignCenter);
            topLayout->addWidget(interfaceLabel);
        }

        auto* mapContainer = new QWidget(card);
        mapContainer->setObjectName("diskMapContainer");
        auto* mapLayout = new QHBoxLayout();
        mapLayout->setContentsMargins(0, 0, 0, 0);
        mapLayout->setSpacing(0);
        mapContainer->setLayout(mapLayout);
        addPartitionSegments(mapLayout, disk, card);

        auto* mapScrollArea = new QScrollArea(card);
        mapScrollArea->setObjectName("diskMapScrollArea");
        mapScrollArea->setWidgetResizable(true);
        mapScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        mapScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        mapScrollArea->setFrameShape(QFrame::NoFrame);
        mapScrollArea->setMinimumHeight(48);
        mapScrollArea->setWidget(mapContainer);

        QString infoText = QString("SMART: %1").arg(smartHealthName(disk.smart.health));
        if (!disk.smart.summary.empty()) {
            infoText += QString(" - %1").arg(toQString(disk.smart.summary));
        }
        if (!disk.smart.temperature.empty()) {
            infoText += QString(" - %1").arg(toQString(disk.smart.temperature));
        }
        if (!disk.smart.interfaceSpeed.empty()) {
            infoText += QString(" - %1").arg(toQString(disk.smart.interfaceSpeed));
        } else if (!disk.interfaceSpeed.empty()) {
            infoText += QString(" - %1").arg(toQString(disk.interfaceSpeed));
        }
        if (disk.sectorSizeBytes != 0) {
            infoText += QString(" - sector %1 B").arg(disk.sectorSizeBytes);
        }
        if (!disk.firmwareRevision.empty()) {
            infoText += QString(" - fw %1").arg(toQString(disk.firmwareRevision));
        }

        auto* infoLabel = new QLabel(infoText, card);
        infoLabel->setObjectName("metricLabel");
        infoLabel->setWordWrap(true);

        layout->addLayout(topLayout);
        layout->addWidget(mapScrollArea);

        for (const auto& partition : disk.partitions) {
            layout->addWidget(createPartitionRow(partition, card));
        }

        for (const auto& range : disk.unallocatedRanges) {
            layout->addWidget(createUnallocatedRow(range, card));
        }

        layout->addWidget(infoLabel);
        return card;
    }

    void addPartitionSegments(QHBoxLayout* mapLayout, const DiskViewModel& disk, QWidget* parent)
    {
        struct Segment {
            QString label;
            std::uint64_t sizeBytes = 0;
            QString objectName;
        };

        std::vector<Segment> segments;
        for (const auto& partition : disk.partitions) {
            segments.push_back(Segment{
                toQString(partition.label.empty() ? partition.typeName : partition.label),
                partition.sizeBytes,
                partition.system ? "systemSegment"
                    : partition.status == PartitionViewStatus::Recovery ? "recoverySegment"
                                                                         : "dataSegment",
            });
        }

        for (const auto& range : disk.unallocatedRanges) {
            segments.push_back(Segment{"Unallocated", range.sizeBytes, "freeSegment"});
        }

        if (segments.empty()) {
            segments.push_back(Segment{"No layout", 1, "freeSegment"});
        }

        const auto totalSegmentBytes = std::accumulate(
            segments.begin(),
            segments.end(),
            std::uint64_t{0},
            [](std::uint64_t total, const Segment& segment) {
                return total + segment.sizeBytes;
            });

        for (const auto& segment : segments) {
            const auto percent = totalSegmentBytes == 0
                ? 0.0
                : (static_cast<double>(segment.sizeBytes) * 100.0) / static_cast<double>(totalSegmentBytes);
            const bool showText = percent >= 8.0 && segment.sizeBytes >= 512ULL * 1024ULL * 1024ULL;

            auto* label = new QLabel(showText ? segment.label : QString(), parent);
            label->setObjectName(segment.objectName);
            label->setAlignment(Qt::AlignCenter);
            label->setMinimumHeight(34);
            const auto textWidth = showText ? QFontMetrics(label->font()).width(segment.label) + 12 : 4;
            label->setMinimumWidth(textWidth);
            label->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
            label->setToolTip(QString("%1 - %2").arg(segment.label).arg(formatBytes(segment.sizeBytes)));

            const auto stretch = std::max(1, static_cast<int>(segment.sizeBytes / (128ULL * 1024ULL * 1024ULL)));
            mapLayout->addWidget(label, stretch);
        }
    }

    QWidget* createPartitionRow(const PartitionViewModel& partition, QWidget* parent)
    {
        auto* row = new QWidget(parent);
        row->setObjectName("partitionRow");

        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(10, 8, 10, 8);
        layout->setSpacing(10);

        const auto name = partition.label.empty() ? partition.typeName : partition.label;
        auto* titleLabel = new QLabel(toQString(name.empty() ? "Partition" : name), row);
        titleLabel->setObjectName("metricStrongLabel");
        titleLabel->setMinimumWidth(96);

        const auto mount = !partition.driveLetter.empty()
            ? QString("%1:").arg(toQString(partition.driveLetter))
            : toQString(partition.mountPath.empty() ? "-" : partition.mountPath);
        auto* detailLabel = new QLabel(
            QString("%1 - %2 - %3 - %4 - %5")
                .arg(mount)
                .arg(toQString(partition.fileSystem.empty() ? "unknown fs" : partition.fileSystem))
                .arg(formatBytes(partition.sizeBytes))
                .arg(statusName(partition.status))
                .arg(roleName(partition.role)),
            row);
        detailLabel->setObjectName("metricLabel");
        detailLabel->setWordWrap(true);

        layout->addWidget(titleLabel);
        layout->addWidget(detailLabel, 1);

        if (!partition.alignedForSsd) {
            auto* warningLabel = new QLabel("alignment", row);
            warningLabel->setObjectName("warningPillLabel");
            warningLabel->setAlignment(Qt::AlignCenter);
            layout->addWidget(warningLabel);
        }

        if (partition.system || partition.boot || partition.readOnly) {
            auto* protectedLabel = new QLabel("protected", row);
            protectedLabel->setObjectName("warningPillLabel");
            protectedLabel->setAlignment(Qt::AlignCenter);
            layout->addWidget(protectedLabel);
        }

        if (partition.encryption != EncryptionViewKind::None
            && partition.encryption != EncryptionViewKind::Unknown) {
            auto* encryptionLabel = new QLabel(encryptionName(partition.encryption), row);
            encryptionLabel->setObjectName("warningPillLabel");
            encryptionLabel->setAlignment(Qt::AlignCenter);
            layout->addWidget(encryptionLabel);
        }

        return row;
    }

    QWidget* createUnallocatedRow(const RangeViewModel& range, QWidget* parent)
    {
        auto* row = new QWidget(parent);
        row->setObjectName("partitionRow");

        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(10, 8, 10, 8);
        layout->setSpacing(10);

        auto* titleLabel = new QLabel("Unallocated", row);
        titleLabel->setObjectName("metricStrongLabel");
        auto* detailLabel = new QLabel(formatBytes(range.sizeBytes), row);
        detailLabel->setObjectName("metricLabel");

        layout->addWidget(titleLabel);
        layout->addWidget(detailLabel, 1);
        return row;
    }

    QWidget* createOperationsPanel()
    {
        auto* panel = new QWidget(listContainer_);
        panel->setObjectName("volumeCard");

        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->setSpacing(10);

        auto* title = new QLabel("Operation planning", panel);
        title->setObjectName("volumeNameLabel");
        layout->addWidget(title);

        if (operations_.empty()) {
            auto* empty = new QLabel("No pending operations.", panel);
            empty->setObjectName("metricLabel");
            layout->addWidget(empty);
            return panel;
        }

        for (const auto& operation : operations_) {
            auto* row = new QLabel(
                QString("%1 - %2 - %3")
                    .arg(toQString(operation.title))
                    .arg(toQString(operation.status))
                    .arg(riskName(operation.risk)),
                panel);
            row->setObjectName(operation.risk == OperationViewRisk::Critical
                    || operation.risk == OperationViewRisk::Destructive
                ? "warningTextLabel"
                : "metricLabel");
            row->setWordWrap(true);
            layout->addWidget(row);

            for (const auto& note : operation.previewNotes) {
                auto* noteLabel = new QLabel(QString("Preview: %1").arg(toQString(note)), panel);
                noteLabel->setObjectName("metricLabel");
                noteLabel->setWordWrap(true);
                layout->addWidget(noteLabel);
            }
        }

        return panel;
    }

    void clearVolumes()
    {
        while (auto* item = listLayout_->takeAt(0)) {
            if (auto* widget = item->widget()) {
                widget->deleteLater();
            }

            delete item;
        }
    }

    void trigger(UiCommand command)
    {
        if (handler_) {
            handler_(command);
        }
    }

    void applyStyle()
    {
        const auto background = toCssColor(options_.theme.background);
        const auto surface = toCssColor(options_.theme.surface);
        const auto text = toCssColor(options_.theme.text);
        const auto mutedText = toCssColor(options_.theme.mutedText);
        const auto accent = toCssColor(options_.theme.accent);
        const auto border = toCssColor(options_.theme.border);
        const auto subtle = QStringLiteral("rgb(239, 244, 255)");

        setStyleSheet(QString(R"(
            QMainWindow, QWidget#central, QWidget#listContainer {
                background: %1;
            }

            QLabel#titleLabel {
                color: %3;
                font-size: 30px;
                font-weight: 700;
            }

            QLabel#subtitleLabel, QLabel#summaryLabel, QLabel#volumePathLabel,
            QLabel#metricLabel, QLabel#statusLabel, QLabel#emptyLabel,
            QLabel#warningTextLabel {
                color: %4;
                font-size: 13px;
            }

            QLabel#warningTextLabel {
                color: rgb(174, 73, 0);
            }

            QLabel#metricStrongLabel {
                color: %3;
                font-size: 13px;
                font-weight: 650;
            }

            QLabel#summaryLabel {
                font-size: 14px;
                font-weight: 600;
            }

            QLabel#volumeNameLabel {
                color: %3;
                font-size: 17px;
                font-weight: 650;
            }

            QWidget#volumeCard {
                background: %2;
                border: 1px solid %6;
                border-radius: 8px;
            }

            QLabel#pillLabel {
                background: %7;
                color: %5;
                border: 1px solid %6;
                border-radius: 8px;
                padding: 5px 10px;
                font-size: 12px;
                font-weight: 600;
            }

            QLabel#warningPillLabel {
                background: rgb(255, 248, 237);
                color: rgb(174, 73, 0);
                border: 1px solid rgb(250, 214, 165);
                border-radius: 8px;
                padding: 5px 10px;
                font-size: 12px;
                font-weight: 600;
            }

            QPushButton#refreshButton {
                background: %5;
                color: white;
                border: none;
                border-radius: 8px;
                padding: 9px 16px;
                font-size: 13px;
                font-weight: 650;
            }

            QPushButton#secondaryButton {
                background: %2;
                color: %3;
                border: 1px solid %6;
                border-radius: 8px;
                padding: 9px 14px;
                font-size: 13px;
                font-weight: 650;
            }

            QPushButton#dangerButton {
                background: rgb(174, 73, 0);
                color: white;
                border: none;
                border-radius: 8px;
                padding: 9px 14px;
                font-size: 13px;
                font-weight: 650;
            }

            QWidget#partitionRow {
                background: rgb(249, 250, 252);
                border: 1px solid %6;
                border-radius: 8px;
            }

            QLabel#dataSegment, QLabel#systemSegment, QLabel#recoverySegment, QLabel#freeSegment {
                border-radius: 0;
                padding: 0;
                font-size: 12px;
                font-weight: 650;
            }

            QLabel#dataSegment {
                background: rgb(224, 236, 255);
                color: rgb(31, 75, 160);
            }

            QLabel#systemSegment {
                background: rgb(224, 248, 238);
                color: rgb(13, 102, 77);
            }

            QLabel#recoverySegment {
                background: rgb(247, 232, 255);
                color: rgb(101, 50, 145);
            }

            QLabel#freeSegment {
                background: rgb(240, 242, 246);
                color: %4;
            }

            QPushButton#refreshButton:hover {
                background: rgb(33, 95, 232);
            }

            QPushButton#refreshButton:pressed {
                background: rgb(25, 77, 190);
            }

            QScrollArea#volumeScrollArea {
                background: transparent;
                border: none;
            }

            QScrollArea#diskMapScrollArea {
                background: transparent;
                border: none;
            }

            QWidget#diskMapContainer {
                background: transparent;
            }

            QProgressBar#usageProgressBar {
                background: rgb(235, 240, 247);
                border: none;
                border-radius: 4px;
            }

            QProgressBar#usageProgressBar::chunk {
                background: %5;
                border-radius: 4px;
            }
        )")
                          .arg(background)
                          .arg(surface)
                          .arg(text)
                          .arg(mutedText)
                          .arg(accent)
                          .arg(border)
                          .arg(subtle));
    }

    WindowOptions options_;
    UiCommandHandler handler_;
    QPushButton* refreshButton_ = nullptr;
    QPushButton* readOnlyButton_ = nullptr;
    QPushButton* applyButton_ = nullptr;
    QPushButton* clearButton_ = nullptr;
    QLabel* summaryLabel_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QScrollArea* scrollArea_ = nullptr;
    QWidget* listContainer_ = nullptr;
    QVBoxLayout* listLayout_ = nullptr;
    std::vector<OperationViewModel> operations_;
    std::vector<OperationCatalogItemViewModel> catalog_;
    std::vector<DiskViewModel> currentDisks_;
    bool readOnlyMode_ = true;
};

class QtUiHost final : public IUiHost {
public:
    QtUiHost()
    {
        ensureApplication();
    }

    void initialize(WindowOptions options) override
    {
        options_ = std::move(options);
        ensureWindow();
    }

    void setCommandHandler(UiCommandHandler handler) override
    {
        handler_ = std::move(handler);
        if (window_) {
            window_->setCommandHandler(handler_);
        }
    }

    void setVolumes(std::vector<VolumeViewModel> volumes) override
    {
        volumes_ = std::move(volumes);
        if (window_) {
            window_->displayVolumes(volumes_);
        }
    }

    void setDisks(std::vector<DiskViewModel> disks) override
    {
        disks_ = std::move(disks);
        if (window_) {
            window_->displayDisks(disks_);
        }
    }

    void setOperationQueue(std::vector<OperationViewModel> operations) override
    {
        operations_ = std::move(operations);
        if (window_) {
            window_->displayOperations(operations_);
        }
    }

    void setOperationCatalog(std::vector<OperationCatalogItemViewModel> operations) override
    {
        catalog_ = std::move(operations);
        if (window_) {
            window_->displayCatalog(catalog_);
        }
    }

    void setReadOnlyMode(bool enabled) override
    {
        readOnlyMode_ = enabled;
        if (window_) {
            window_->setReadOnlyMode(enabled);
        }
    }

    void show() override
    {
        ensureWindow();
        window_->show();
        QTimer::singleShot(0, window_.get(), [this]() {
            if (window_) {
                window_->requestRefresh();
            }
        });
    }

    void notify(UiMessage message) override
    {
        messages_.push_back(std::move(message));
        if (window_) {
            window_->showMessage(messages_.back());
        }
    }

    int run() override
    {
        return QApplication::exec();
    }

private:
    void ensureApplication()
    {
        if (QCoreApplication::instance() != nullptr) {
            return;
        }

        arguments_.push_back("Spacee");
        for (auto& argument : arguments_) {
            argv_.push_back(argument.data());
        }

        argc_ = static_cast<int>(argv_.size());
        app_ = std::make_unique<QApplication>(argc_, argv_.data());
        QApplication::setApplicationName("Spacee");
        QApplication::setOrganizationName("Spacee");
        QApplication::setStyle("Fusion");
    }

    void ensureWindow()
    {
        if (window_) {
            return;
        }

        window_ = std::make_unique<SpaceeWindow>(options_);
        window_->setCommandHandler(handler_);

        if (!volumes_.empty()) {
            window_->displayVolumes(volumes_);
        }
        if (!catalog_.empty()) {
            window_->displayCatalog(catalog_);
        }
        if (!operations_.empty()) {
            window_->displayOperations(operations_);
        }
        window_->setReadOnlyMode(readOnlyMode_);
        if (!disks_.empty()) {
            window_->displayDisks(disks_);
        }

        for (const auto& message : messages_) {
            window_->showMessage(message);
        }
    }

    int argc_ = 0;
    std::vector<std::string> arguments_;
    std::vector<char*> argv_;
    std::unique_ptr<QApplication> app_;
    WindowOptions options_;
    UiCommandHandler handler_;
    std::vector<VolumeViewModel> volumes_;
    std::vector<DiskViewModel> disks_;
    std::vector<OperationViewModel> operations_;
    std::vector<OperationCatalogItemViewModel> catalog_;
    std::vector<UiMessage> messages_;
    std::unique_ptr<SpaceeWindow> window_;
    bool readOnlyMode_ = true;
};

} // namespace

namespace detail {

std::unique_ptr<IUiHost> createQtUiHost()
{
    return std::make_unique<QtUiHost>();
}

} // namespace detail
} // namespace spacee::ui
