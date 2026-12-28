#pragma once
#include <QColor>
#include <QPalette>

// The notebook is intentionally a light surface. Give all controls and popups
// matching foregrounds rather than mixing it with a system dark-mode palette.
namespace StickyTheme {
inline QPalette palette() {
    QPalette p;
    p.setColor(QPalette::Window, QColor("#F7F5EF"));
    p.setColor(QPalette::WindowText, QColor("#20362C"));
    p.setColor(QPalette::Base, QColor("#FFFFFF"));
    p.setColor(QPalette::AlternateBase, QColor("#EEF1EA"));
    p.setColor(QPalette::Text, QColor("#20362C"));
    p.setColor(QPalette::PlaceholderText, QColor("#52614F"));
    p.setColor(QPalette::Button, QColor("#DCE7D8"));
    p.setColor(QPalette::ButtonText, QColor("#20362C"));
    p.setColor(QPalette::Highlight, QColor("#285A40"));
    p.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
    p.setColor(QPalette::ToolTipBase, QColor("#20362C"));
    p.setColor(QPalette::ToolTipText, QColor("#FFFFFF"));
    p.setColor(QPalette::Light, QColor("#FFFFFF"));
    p.setColor(QPalette::Midlight, QColor("#E5EBDD"));
    p.setColor(QPalette::Mid, QColor("#79917C"));
    p.setColor(QPalette::Dark, QColor("#52614F"));
    p.setColor(QPalette::Shadow, QColor("#20362C"));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, QColor("#59695D"));
    p.setColor(QPalette::Disabled, QPalette::Button, QColor("#E3E8DF"));
    p.setColor(QPalette::Disabled, QPalette::Base, QColor("#E3E8DF"));
    return p;
}
}
