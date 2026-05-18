#include "spacee/disk/OperationPlanner.hpp"

#include <algorithm>
#include <utility>

namespace spacee::disk {

OperationPlanner::OperationPlanner(IDiskService& service)
    : service_(service)
{
}

const std::vector<QueuedOperation>& OperationPlanner::queue() const noexcept
{
    return queue_;
}

const std::vector<OperationLogEntry>& OperationPlanner::log() const noexcept
{
    return log_;
}

QueuedOperation OperationPlanner::add(DiskOperationRequest request)
{
    auto validation = service_.validateOperation(request);

    if (readOnlyMode_ && validation.risk != OperationRisk::ReadOnly) {
        validation.support = OperationSupport::BlockedBySafety;
        validation.canQueue = false;
        validation.canApply = false;
        validation.warnings.push_back("Read-only mode is enabled.");
    }

    QueuedOperation operation;
    operation.id = nextOperationId_++;
    operation.request = std::move(request);
    operation.validation = std::move(validation);
    operation.status = operation.validation.canQueue ? QueuedOperationStatus::Planned
                                                     : QueuedOperationStatus::Blocked;

    queue_.push_back(operation);
    appendLog(operation.id, operation.validation.title, operation.validation.summary);
    return operation;
}

bool OperationPlanner::remove(std::uint64_t operationId)
{
    const auto previousSize = queue_.size();
    queue_.erase(
        std::remove_if(queue_.begin(), queue_.end(), [operationId](const QueuedOperation& operation) {
            return operation.id == operationId && operation.status == QueuedOperationStatus::Planned;
        }),
        queue_.end());

    const bool removed = queue_.size() != previousSize;
    if (removed) {
        appendLog(operationId, "Operation cancelled", "The planned operation was removed before apply.");
    }

    return removed;
}

void OperationPlanner::clear()
{
    for (auto& operation : queue_) {
        if (operation.status == QueuedOperationStatus::Planned) {
            operation.status = QueuedOperationStatus::Cancelled;
        }
    }

    queue_.clear();
    appendLog(0, "Queue cleared", "All pending operations were removed.");
}

std::vector<OperationResult> OperationPlanner::apply()
{
    std::vector<OperationResult> results;

    for (auto& operation : queue_) {
        if (operation.status != QueuedOperationStatus::Planned || !operation.validation.canApply) {
            continue;
        }

        if (readOnlyMode_ && operation.validation.risk != OperationRisk::ReadOnly) {
            operation.status = QueuedOperationStatus::Blocked;
            OperationResult result;
            result.message = "Read-only mode blocked the operation.";
            results.push_back(result);
            appendLog(operation.id, "Operation blocked", result.message);
            continue;
        }

        auto result = service_.executeOperation(operation.request);
        operation.status = result.success ? QueuedOperationStatus::Applied : QueuedOperationStatus::Failed;
        appendLog(operation.id, result.success ? "Operation applied" : "Operation failed", result.message);
        results.push_back(std::move(result));
    }

    queue_.erase(
        std::remove_if(queue_.begin(), queue_.end(), [](const QueuedOperation& operation) {
            return operation.status == QueuedOperationStatus::Applied
                || operation.status == QueuedOperationStatus::Cancelled;
        }),
        queue_.end());

    return results;
}

void OperationPlanner::setReadOnlyMode(bool enabled) noexcept
{
    readOnlyMode_ = enabled;
}

bool OperationPlanner::readOnlyMode() const noexcept
{
    return readOnlyMode_;
}

void OperationPlanner::appendLog(std::uint64_t operationId, std::string title, std::string message)
{
    log_.push_back(OperationLogEntry{
        nextLogId_++,
        operationId,
        std::move(title),
        std::move(message),
    });
}

} // namespace spacee::disk
