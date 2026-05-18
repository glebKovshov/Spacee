#include "spacee/ui/UiHostFactory.hpp"

#include "HeadlessUiHost.hpp"

#if defined(SPACEE_WITH_QT)
#include "qt/QtUiHost.hpp"
#endif

namespace spacee::ui {

std::unique_ptr<IUiHost> createUiHost()
{
#if defined(SPACEE_WITH_QT)
    return detail::createQtUiHost();
#else
    return detail::createHeadlessUiHost();
#endif
}

} // namespace spacee::ui
