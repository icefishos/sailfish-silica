#ifndef SILICAPALETTE_P_H
#define SILICAPALETTE_P_H

#include "silicapalette.h"
#include "themecolors.h"

#include <QPointer>
#include <QVector>

namespace Silica {

class PalettePrivate
{
public:
    static PalettePrivate *get(Palette *palette) { return palette->d_func(); }

    explicit PalettePrivate(Palette *q);
    ~PalettePrivate();
    void init();

    Theme::ColorScheme colorScheme() const { return m_colorScheme; }
    void setColorScheme(Theme::ColorScheme scheme);
    void resetColorScheme();
    bool hasExplicitColorScheme() const { return m_explicitColorScheme; }
    // Take over the parent's scheme, unless this palette has its own.
    void followColorScheme();

    const QColor &color(ColorIndex index) const { return m_colors[int(index)]; }
    bool isExplicit(ColorIndex index) const { return m_explicit[int(index)]; }
    void setColor(ColorIndex index, const QColor &color, bool isExplicit = true);
    void resetColor(ColorIndex index);

    void updateParent(PalettePrivate *parent);

    // Palettes are kept in linked lists: there is one for every item on the screen.
    void linkTo(PalettePrivate **list);

    // A handler may destroy or move palettes, so this goes through a copy of the list.
    template <typename Function>
    static void forEach(PalettePrivate *list, Function function)
    {
        QVector<QPointer<Palette>> palettes;
        for (PalettePrivate *palette = list; palette; palette = palette->m_next)
            palettes.append(palette->q_ptr);
        // New palettes are put in front: go backwards to reach the oldest first.
        for (int i = palettes.count() - 1; i >= 0; --i) {
            if (palettes.at(i))
                function(get(palettes.at(i)));
        }
    }

private:
    Theme::ColorScheme parentColorScheme() const;
    const QColor &parentColor(ColorIndex index) const;
    void applyColorScheme(Theme::ColorScheme scheme);
    void updateColors();
    void unlink();

    Palette *q_ptr;
    ThemeColors *m_themeColors;
    PalettePrivate *m_parent = nullptr;
    PalettePrivate *m_children = nullptr;
    PalettePrivate *m_next = nullptr;
    PalettePrivate **m_previous = nullptr;
    QColor m_colors[int(ColorIndex::ColorCount)];
    bool m_explicit[int(ColorIndex::ColorCount)] = {};
    bool m_explicitColorScheme = false;
    Theme::ColorScheme m_colorScheme = Theme::LightOnDark;
};

} // namespace Silica

#endif // SILICAPALETTE_P_H
