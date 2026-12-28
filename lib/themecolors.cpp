#include "themecolors.h"
#include "silicapalette_p.h"
#include "silicatheme_p.h"
#include "silicatheme.h"

#include <QDebug>

namespace Silica {

ThemeColors::ThemeColors(ThemePrivate *theme)
    : MDConfGroup("/desktop/jolla/theme/color", nullptr, BindProperties)
    , m_theme(theme)
{
}

ThemeColors::~ThemeColors()
{
}

void ThemeColors::setColor(ColorIndex index, const QColor &color)
{
    Entry &entry = m_entries[int(index)];
    entry.source = Application;
    if (entry.pending != color) {
        entry.pending = color;
        m_theme->scheduleUpdate();
    }
}

void ThemeColors::configure(ColorIndex index, const QString &value)
{
    Entry &entry = m_entries[int(index)];
    if (entry.source == Application)
        return;

    const QColor color(value);
    if (!color.isValid() && !value.isEmpty())
        qWarning() << "Invalid theme color defined:" << value;
    entry.source = color.isValid() ? Configuration : Default;
    entry.pending = color.isValid() ? color : defaultColor(index);
    if (entry.pending != entry.color)
        m_theme->scheduleUpdate();
}

QColor ThemeColors::defaultColor(ColorIndex index) const
{
    if (index == ColorIndex::Highlight)
        return QColor(127, 223, 255);
    return colorForScheme(index, m_theme->m_colorScheme, color(ColorIndex::Highlight));
}

QColor ThemeColors::colorForScheme(ColorIndex index, Theme::ColorScheme scheme, const QColor &highlight)
{
    const bool dark = scheme == Theme::DarkOnLight;

    switch (index) {
    case ColorIndex::Primary:
        return dark ? QColor(0, 0, 0) : QColor(255, 255, 255);
    case ColorIndex::Secondary:
        return dark ? QColor(69, 69, 69) : QColor(186, 186, 186);
    case ColorIndex::Highlight:
        return Theme::highlightFromColor(highlight, scheme);
    case ColorIndex::SecondaryHighlight:
        return Theme::secondaryHighlightFromColor(highlight, scheme);
    case ColorIndex::HighlightBackground:
        return Theme::highlightBackgroundFromColor(highlight, scheme);
    case ColorIndex::HighlightDimmer:
        return Theme::highlightDimmerFromColor(highlight, scheme);
    case ColorIndex::OverlayBackground:
        return dark ? QColor(0xEE, 0xEE, 0xEE) : QColor(Qt::black);
    case ColorIndex::BackgroundGlow:
        return dark ? highlight : QColor(Qt::transparent);
    case ColorIndex::Error:
        return dark ? QColor("#f62929") : QColor("#ff4d4d");
    case ColorIndex::WallpaperOverlay:
        return dark ? QColor(255, 255, 255, 0x5A) : QColor(0, 0, 0, 0x99);
    case ColorIndex::CoverOverlay:
        return dark ? QColor::fromHsvF(highlight.hueF(), 0.5, 1.0, 0.3).toRgb()
                    : QColor::fromHsvF(highlight.hueF(), 1.0, 0.4, 0.5).toRgb();
    default:
        return QColor();
    }
}

void ThemeColors::update()
{
    for (int i = 0; i < int(ColorIndex::ColorCount); ++i) {
        const ColorIndex index = ColorIndex(i);
        Entry &entry = m_entries[i];
        if (entry.source == Default)
            entry.pending = defaultColor(index);
        if (entry.color == entry.pending)
            continue;

        entry.color = entry.pending;
        emit m_theme->colorChanged(i);
        PalettePrivate::forEach(m_palettes, [index](PalettePrivate *palette) {
            if (!palette->isExplicit(index))
                palette->resetColor(index);
        });
    }

    PalettePrivate::forEach(m_palettes, [](PalettePrivate *palette) {
        palette->followColorScheme();
    });
}

void ThemeColors::addPalette(PalettePrivate *palette)
{
    palette->linkTo(&m_palettes);
}

} // namespace Silica
