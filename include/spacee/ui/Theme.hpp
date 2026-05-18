#pragma once

#include <cstdint>
#include <string>

namespace spacee::ui {

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

struct Theme {
    std::string name;
    Color background;
    Color surface;
    Color text;
    Color mutedText;
    Color accent;
    Color border;
};

Theme makeSpaceeLightTheme();

} // namespace spacee::ui
