#include "stdafx.h"
#include "CodeColors.h"

CodeColors CodeColors::of(const ThemeColors& t)
{
    CodeColors c;
    if (t.id == "matrix") {
        c = {"#33FF85", "#5FD7A0", "#A3FFA3", "#00FF66", t.textSecondary, "#E4FFE4", "#B8F5B8", {}, QColor(0, 255, 102, 22)};
    } else if (t.id == "cyberpunk") {
        c = {"#FF007F", "#FF6AD5", "#00F0FF", "#FFE600", t.textSecondary, "#F5E9FF", "#00FFA3", {}, QColor(255, 0, 127, 22)};
    } else if (t.id == "nordic_frost") {
        c = {"#81A1C1", "#8FBCBB", "#88C0D0", "#B48EAD", t.textSecondary, "#E5E9F0", "#A3BE8C", {}, QColor(136, 192, 208, 22)};
    } else if (t.isDark) {
        c = {"#569CD6", "#4EC9B0", "#DCDCAA", "#B5CEA8", "#6A9955", "#9CDCFE", "#C586C0", {}, QColor(255, 255, 255, 10)};
    } else {
        c = {"#0033B3", "#267F99", "#795E26", "#098658", "#3F7F3F", "#001080", "#8A1C9C", {}, QColor(0, 0, 0, 8)};
    }
    c.bracket = t.primaryAccent;
    c.bracket.setAlpha(t.isDark ? 90 : 60);
    return c;
}
