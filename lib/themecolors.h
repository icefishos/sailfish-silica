#ifndef THEMECOLORS_H
#define THEMECOLORS_H

#include <QColor>
#include <silicatheme.h>
#include <silicatheme_p.h>
#include <mdconfgroup.h>

namespace Silica {

class PalettePrivate;
class ThemePrivate;

// The theme's own colours. A change is held back until the theme applies it with update().
class ThemeColors : public MDConfGroup {
    Q_OBJECT
    Q_PROPERTY(QString primary WRITE setPrimary)
    Q_PROPERTY(QString secondary WRITE setSecondary)
    Q_PROPERTY(QString highlight WRITE setHighlight)
    Q_PROPERTY(QString secondaryHighlight WRITE setSecondaryHighlight)
    Q_PROPERTY(QString highlightBackground WRITE setHighlightBackground)
    Q_PROPERTY(QString highlightDimmer WRITE setHighlightDimmer)
    Q_PROPERTY(QString overlayBackground WRITE setOverlayBackground)
    Q_PROPERTY(QString backgroundGlow WRITE setBackgroundGlow)
    Q_PROPERTY(QString error WRITE setError)

public:
    explicit ThemeColors(ThemePrivate *theme);
    ~ThemeColors();
    using MDConfGroup::resolveMetaObject;

    const QColor &color(ColorIndex index) const { return m_entries[int(index)].color; }
    // Set by the application; the configuration no longer changes this colour.
    void setColor(ColorIndex index, const QColor &color);
    void update();

    static QColor colorForScheme(ColorIndex index, Theme::ColorScheme scheme, const QColor &highlight);

    void setPrimary(const QString &value) { configure(ColorIndex::Primary, value); }
    void setSecondary(const QString &value) { configure(ColorIndex::Secondary, value); }
    void setHighlight(const QString &value) { configure(ColorIndex::Highlight, value); }
    void setSecondaryHighlight(const QString &value) { configure(ColorIndex::SecondaryHighlight, value); }
    void setHighlightBackground(const QString &value) { configure(ColorIndex::HighlightBackground, value); }
    void setHighlightDimmer(const QString &value) { configure(ColorIndex::HighlightDimmer, value); }
    void setOverlayBackground(const QString &value) { configure(ColorIndex::OverlayBackground, value); }
    void setBackgroundGlow(const QString &value) { configure(ColorIndex::BackgroundGlow, value); }
    void setError(const QString &value) { configure(ColorIndex::Error, value); }

    // Palettes without a parent.
    void addPalette(PalettePrivate *palette);

private:
    enum Source { Default, Configuration, Application };
    struct Entry {
        QColor color;       // in use
        QColor pending;     // to be applied by update()
        Source source = Default;
    };

    QColor defaultColor(ColorIndex index) const;
    void configure(ColorIndex index, const QString &value);

    ThemePrivate *m_theme;
    PalettePrivate *m_palettes = nullptr;
    Entry m_entries[int(ColorIndex::ColorCount)];
};

} // namespace Silica

#endif // THEMECOLORS_H
