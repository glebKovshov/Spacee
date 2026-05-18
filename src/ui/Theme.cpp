#include "spacee/ui/Theme.hpp"

namespace spacee::ui {

Theme makeSpaceeLightTheme()
{
    return Theme{
        "Spacee Light",
        Color{250, 251, 252, 255},
        Color{255, 255, 255, 255},
        Color{24, 29, 36, 255},
        Color{102, 112, 133, 255},
        Color{45, 111, 255, 255},
        Color{226, 232, 240, 255},
    };
}

} // namespace spacee::ui
