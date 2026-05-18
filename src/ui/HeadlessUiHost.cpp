#include "HeadlessUiHost.hpp"

#include <utility>
#include <vector>

namespace spacee::ui {
namespace {

class HeadlessUiHost final : public IUiHost {
public:
    void initialize(WindowOptions options) override
    {
        options_ = std::move(options);
    }

    void setCommandHandler(UiCommandHandler handler) override
    {
        handler_ = std::move(handler);
    }

    void setVolumes(std::vector<VolumeViewModel> volumes) override
    {
        volumes_ = std::move(volumes);
    }

    void setDisks(std::vector<DiskViewModel> disks) override
    {
        disks_ = std::move(disks);
    }

    void setOperationQueue(std::vector<OperationViewModel> operations) override
    {
        operations_ = std::move(operations);
    }

    void setOperationCatalog(std::vector<OperationCatalogItemViewModel> operations) override
    {
        catalog_ = std::move(operations);
    }

    void setReadOnlyMode(bool enabled) override
    {
        readOnlyMode_ = enabled;
    }

    void show() override
    {
        visible_ = true;
    }

    void notify(UiMessage message) override
    {
        messages_.push_back(std::move(message));
    }

    int run() override
    {
        if (visible_ && handler_) {
            handler_(UiCommand::RefreshVolumes);
        }

        return 0;
    }

private:
    WindowOptions options_;
    UiCommandHandler handler_;
    std::vector<VolumeViewModel> volumes_;
    std::vector<DiskViewModel> disks_;
    std::vector<OperationViewModel> operations_;
    std::vector<OperationCatalogItemViewModel> catalog_;
    std::vector<UiMessage> messages_;
    bool visible_ = false;
    bool readOnlyMode_ = true;
};

} // namespace

namespace detail {

std::unique_ptr<IUiHost> createHeadlessUiHost()
{
    return std::make_unique<HeadlessUiHost>();
}

} // namespace detail
} // namespace spacee::ui
