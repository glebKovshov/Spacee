#pragma once

#include "spacee/disk/DiskTypes.hpp"
#include "spacee/disk/IDiskService.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace spacee::disk {

enum class QueuedOperationStatus {
    Planned,
    Blocked,
    Applied,
    Failed,
    Cancelled
};

struct QueuedOperation {
    std::uint64_t id = 0;
    DiskOperationRequest request;
    OperationValidation validation;
    QueuedOperationStatus status = QueuedOperationStatus::Planned;
};

struct OperationLogEntry {
    std::uint64_t id = 0;
    std::uint64_t operationId = 0;
    std::string title;
    std::string message;
};

class OperationPlanner {
public:
    explicit OperationPlanner(IDiskService& service);

    const std::vector<QueuedOperation>& queue() const noexcept;
    const std::vector<OperationLogEntry>& log() const noexcept;

    QueuedOperation add(DiskOperationRequest request);
    bool remove(std::uint64_t operationId);
    void clear();
    std::vector<OperationResult> apply();

    void setReadOnlyMode(bool enabled) noexcept;
    bool readOnlyMode() const noexcept;

private:
    void appendLog(std::uint64_t operationId, std::string title, std::string message);

    IDiskService& service_;
    std::vector<QueuedOperation> queue_;
    std::vector<OperationLogEntry> log_;
    std::uint64_t nextOperationId_ = 1;
    std::uint64_t nextLogId_ = 1;
    bool readOnlyMode_ = true;
};

} // namespace spacee::disk
