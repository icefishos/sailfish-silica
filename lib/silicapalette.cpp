#include "silicapalette.h"
#include "silicapalette_p.h"
#include "silicatheme_p.h"

namespace Silica {

PalettePrivate::PalettePrivate(Palette *q)
    : q_ptr(q)
    , m_themeColors(ThemePrivate::instance()->themeColors())
{
}

void PalettePrivate::init()
{
    m_themeColors->addPalette(this);
    updateColors();
}

PalettePrivate::~PalettePrivate()
{
    while (PalettePrivate *child = m_children) {
        child->m_parent = nullptr;
        m_themeColors->addPalette(child);
    }
    unlink();
}

void PalettePrivate::linkTo(PalettePrivate **list)
{
    unlink();
    m_next = *list;
    m_previous = list;
    if (m_next)
        m_next->m_previous = &m_next;
    *list = this;
}

void PalettePrivate::unlink()
{
    if (m_previous)
        *m_previous = m_next;
    if (m_next)
        m_next->m_previous = m_previous;
    m_next = nullptr;
    m_previous = nullptr;
}

Theme::ColorScheme PalettePrivate::parentColorScheme() const
{
    return m_parent ? m_parent->m_colorScheme : ThemePrivate::instance()->m_colorScheme;
}

const QColor &PalettePrivate::parentColor(ColorIndex index) const
{
    return m_parent ? m_parent->color(index) : m_themeColors->color(index);
}

void PalettePrivate::setColorScheme(Theme::ColorScheme scheme)
{
    m_explicitColorScheme = true;
    if (m_colorScheme != scheme)
        applyColorScheme(scheme);
}

void PalettePrivate::resetColorScheme()
{
    m_explicitColorScheme = false;
    followColorScheme();
}

void PalettePrivate::followColorScheme()
{
    if (!m_explicitColorScheme && m_colorScheme != parentColorScheme())
        applyColorScheme(parentColorScheme());
}

void PalettePrivate::applyColorScheme(Theme::ColorScheme scheme)
{
    m_colorScheme = scheme;
    emit q_ptr->colorSchemeChanged();
    forEach(m_children, [](PalettePrivate *child) { child->followColorScheme(); });
    updateColors();
}

void PalettePrivate::setColor(ColorIndex index, const QColor &color, bool isExplicit)
{
    static void (Palette::* const signalOf[])() = {
        &Palette::primaryColorChanged,
        &Palette::secondaryColorChanged,
        &Palette::highlightColorChanged,
        &Palette::secondaryHighlightColorChanged,
        &Palette::highlightBackgroundColorChanged,
        &Palette::highlightDimmerColorChanged,
        &Palette::overlayBackgroundColorChanged,
        &Palette::backgroundGlowColorChanged,
        &Palette::errorColorChanged,
        &Palette::wallpaperOverlayColorChanged,
        &Palette::coverOverlayColorChanged
    };

    m_explicit[int(index)] = isExplicit;
    if (m_colors[int(index)] == color)
        return;

    m_colors[int(index)] = color;
    emit (q_ptr->*signalOf[int(index)])();

    if (index == ColorIndex::Highlight) {
        for (ColorIndex derived : { ColorIndex::SecondaryHighlight, ColorIndex::HighlightBackground,
                                    ColorIndex::HighlightDimmer, ColorIndex::BackgroundGlow,
                                    ColorIndex::CoverOverlay }) {
            if (!m_explicit[int(derived)])
                resetColor(derived);
        }
    }

    forEach(m_children, [index](PalettePrivate *child) {
        if (!child->isExplicit(index))
            child->resetColor(index);
    });
}

void PalettePrivate::resetColor(ColorIndex index)
{
    // A palette with its own scheme or highlight derives its colours instead of inheriting them.
    if (m_explicitColorScheme || m_explicit[int(ColorIndex::Highlight)]) {
        const QColor highlight = index == ColorIndex::Highlight ? parentColor(index) : color(ColorIndex::Highlight);
        setColor(index, ThemeColors::colorForScheme(index, m_colorScheme, highlight), false);
    } else {
        setColor(index, QColor(parentColor(index)), false);
    }
}

void PalettePrivate::updateParent(PalettePrivate *parent)
{
    if (m_parent == parent)
        return;

    m_parent = parent;
    if (m_parent)
        linkTo(&m_parent->m_children);
    else
        m_themeColors->addPalette(this);
    updateColors();
}

void PalettePrivate::updateColors()
{
    if (!m_explicitColorScheme && m_colorScheme != parentColorScheme()) {
        applyColorScheme(parentColorScheme());
        return;
    }

    for (int i = 0; i < int(ColorIndex::ColorCount); ++i) {
        if (!m_explicit[i])
            resetColor(ColorIndex(i));
    }
}

Palette::Palette(QObject *parent)
    : QObject(parent)
    , d_ptr(new PalettePrivate(this))
{
    d_ptr->init();
}

Palette::~Palette()
{
}

Theme::ColorScheme Palette::colorScheme() const
{
    return d_ptr->colorScheme();
}

void Palette::setColorScheme(Theme::ColorScheme scheme)
{
    d_ptr->setColorScheme(scheme);
}

void Palette::resetColorScheme()
{
    d_ptr->resetColorScheme();
}

QColor Palette::primaryColor() const
{
    return d_ptr->color(ColorIndex::Primary);
}

void Palette::setPrimaryColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::Primary, color);
}

void Palette::resetPrimaryColor()
{
    d_ptr->resetColor(ColorIndex::Primary);
}

QColor Palette::secondaryColor() const
{
    return d_ptr->color(ColorIndex::Secondary);
}

void Palette::setSecondaryColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::Secondary, color);
}

void Palette::resetSecondaryColor() const
{
    d_ptr->resetColor(ColorIndex::Secondary);
}

QColor Palette::highlightColor() const
{
    return d_ptr->color(ColorIndex::Highlight);
}

void Palette::setHighlightColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::Highlight, color);
}

void Palette::resetHighlightColor()
{
    d_ptr->resetColor(ColorIndex::Highlight);
}

QColor Palette::secondaryHighlightColor() const
{
    return d_ptr->color(ColorIndex::SecondaryHighlight);
}

void Palette::setSecondaryHighlightColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::SecondaryHighlight, color);
}

void Palette::resetSecondaryHighlightColor()
{
    d_ptr->resetColor(ColorIndex::SecondaryHighlight);
}

QColor Palette::highlightBackgroundColor()
{
    return d_ptr->color(ColorIndex::HighlightBackground);
}

void Palette::setHighlightBackgroundColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::HighlightBackground, color);
}

void Palette::resetHighlightBackgroundColor()
{
    d_ptr->resetColor(ColorIndex::HighlightBackground);
}

QColor Palette::highlightDimmerColor()
{
    return d_ptr->color(ColorIndex::HighlightDimmer);
}

void Palette::setHighlightDimmerColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::HighlightDimmer, color);
}

void Palette::resetHighlightDimmerColor()
{
    d_ptr->resetColor(ColorIndex::HighlightDimmer);
}

QColor Palette::overlayBackgroundColor() const
{
    return d_ptr->color(ColorIndex::OverlayBackground);
}

void Palette::setOverlayBackgroundColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::OverlayBackground, color);
}

void Palette::resetOverlayBackgroundColor()
{
    d_ptr->resetColor(ColorIndex::OverlayBackground);
}

QColor Palette::backgroundGlowColor() const
{
    return d_ptr->color(ColorIndex::BackgroundGlow);
}

void Palette::setBackgroundGlowColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::BackgroundGlow, color);
}

void Palette::resetBackgroundGlowColor()
{
    d_ptr->resetColor(ColorIndex::BackgroundGlow);
}

QColor Palette::errorColor() const
{
    return d_ptr->color(ColorIndex::Error);
}

void Palette::setErrorColor(const QColor &color)
{
    d_ptr->setColor(ColorIndex::Error, color);
}

void Palette::resetErrorColor()
{
    d_ptr->resetColor(ColorIndex::Error);
}

QColor Palette::wallpaperOverlayColor() const
{
    return d_ptr->color(ColorIndex::WallpaperOverlay);
}

QColor Palette::coverOverlayColor() const
{
    return d_ptr->color(ColorIndex::CoverOverlay);
}

} // namespace Silica
