#ifndef SILICATHEME_P_H
#define SILICATHEME_P_H

#include <silicatheme.h>

#include <QColor>
#include <QSize>
#include <QUrl>
#include <QScopedPointer>
#include <MDConfGroup>
#include <MGConfItem>
#include <QScreen>
#include <QImageReader>
#include <QBasicTimer>
#include <QGuiApplication>

namespace Silica {

class ThemeColors;

enum class ColorIndex {
    Primary,
    Secondary,
    Highlight,
    SecondaryHighlight,
    HighlightBackground,
    HighlightDimmer,
    OverlayBackground,
    BackgroundGlow,
    Error,
    WallpaperOverlay,
    CoverOverlay,
    ColorCount
};

class ThemeSettings : public MDConfGroup
{
    Q_OBJECT
    Q_PROPERTY(int color_scheme WRITE setColorScheme)

public:
    explicit ThemeSettings(ThemePrivate *theme);
    using MDConfGroup::resolveMetaObject;

    void setColorScheme(int scheme);

private:
    ThemePrivate *m_theme;
};

// The wallpaper. Like the colours, a change waits for the theme to call update().
class ThemeBackground : public MDConfGroup
{
    Q_OBJECT
    Q_PROPERTY(QString app_picture_filename WRITE setAppPicture)
    Q_PROPERTY(QString home_picture_filename WRITE setHomePicture)
    Q_PROPERTY(QString pattern WRITE setPattern)
    Q_PROPERTY(QString material WRITE setMaterial)
    Q_PROPERTY(QString filter WRITE setFilter)

public:
    struct Values {
        QUrl appPicture;
        QUrl homePicture;
        QUrl pattern;
        QString material;
        QString filter;
    };

    explicit ThemeBackground(ThemePrivate *theme);
    using MDConfGroup::resolveMetaObject;

    const Values &values() const { return m_values; }
    void update();

    void setAppPicture(const QString &path) { change(&Values::appPicture, QUrl::fromLocalFile(path)); }
    void setHomePicture(const QString &path) { change(&Values::homePicture, QUrl::fromLocalFile(path)); }
    void setPattern(const QString &name) { change(&Values::pattern, QUrl(QLatin1String("image://theme/") + name)); }
    void setMaterial(const QString &material) { change(&Values::material, material); }
    void setFilter(const QString &filter) { change(&Values::filter, filter); }

private:
    template <typename T> void change(T Values::*member, const T &value);

    ThemePrivate *m_theme;
    Values m_values;
    Values m_pending;
};

class ThemePrivate : public QObject
{
    Q_OBJECT

public:
    ThemePrivate();
    static ThemePrivate *instance();
    ThemeColors *themeColors() { return m_themeColors.data(); }
    const ThemeBackground::Values &background() const { return m_background.values(); }

    void setColorScheme(Theme::ColorScheme scheme);
    void setConfiguredColorScheme(int scheme);

    // Colour and wallpaper changes are collected and applied together a moment later.
    void scheduleUpdate();
    void deferUpdates();
    void releaseUpdates();

    Theme::ColorScheme m_colorScheme;
    qreal m_pixelRatio;
    QString m_fontFamilyHeading;
    QString m_fontFamily;

    // Font sizes
    int m_fontSizeTiny;
    int m_fontSizeExtraSmall;
    int m_fontSizeSmall;
    int m_fontSizeMedium;
    int m_fontSizeLarge;
    int m_fontSizeExtraLarge;
    int m_fontSizeHuge;

    // Base font sizes
    int m_fontSizeTinyBase;
    int m_fontSizeExtraSmallBase;
    int m_fontSizeSmallBase;
    int m_fontSizeMediumBase;
    int m_fontSizeHugeBase;
    int m_fontSizeLargeBase;
    int m_fontSizeExtraLargeBase;

    // Item sizes
    qreal m_itemSizeExtraSmall;
    qreal m_itemSizeSmall;
    qreal m_itemSizeMedium;
    qreal m_itemSizeLarge;
    qreal m_itemSizeExtraLarge;
    qreal m_itemSizeHuge;

    // Icon sizes
    qreal m_iconSizeExtraSmall;
    qreal m_iconSizeSmall;
    qreal m_iconSizeSmallPlus;
    qreal m_iconSizeMedium;
    qreal m_iconSizeLarge;
    qreal m_iconSizeExtraLarge;
    qreal m_iconSizeLauncher;

    // Button widths
    qreal m_buttonWidthExtraSmall;
    qreal m_buttonWidthSmall;
    qreal m_buttonWidthMedium;
    qreal m_buttonWidthLarge;

    // Cover sizes
    QSize m_coverSizeSmall;
    QSize m_coverSizeLarge;

    // Padding values
    qreal m_paddingSmall;
    qreal m_paddingMedium;
    qreal m_paddingLarge;

    // Line and margins
    qreal m_lineWidth;
    qreal m_horizontalPageMargin;

    // Animation and physics
    qreal m_flickDeceleration;
    qreal m_maximumFlickVelocity;
    float m_pageStackIndicatorWidth;
    float m_highlightBackgroundOpacity;
    int m_minimumPressHighlightTime;

    // Opacity values
    qreal m_opacityFaint;
    qreal m_opacityLow;
    qreal m_opacityHigh;
    qreal m_opacityOverlay;

    // Static colors
    QColor m_lightPrimaryColor;
    QColor m_lightSecondaryColor;
    QColor m_darkPrimaryColor;
    QColor m_darkSecondaryColor;

    QStringList launcherIconDirectories();
    QString highlightText(const QString &text, const QVariant &pattern, const QColor &color) const;

signals:
    void colorSchemeChanged();
    void colorChanged(int index);
    void backgroundImageChanged();
    void homeBackgroundImageChanged();
    void patternImageChanged();
    void backgroundMaterialChanged();
    void wallpaperFilterChanged();
    void ambienceAboutToChange();
    void fontSizeTinyChanged();
    void fontSizeExtraSmallChanged(); 
    void fontSizeSmallChanged();
    void fontSizeMediumChanged();
    void fontSizeLargeChanged();
    void fontSizeExtraLargeChanged();
    void fontSizeHugeChanged();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    bool m_autoScaleThemeConfValue = false;
    bool m_explicitColorScheme = false;
    bool m_updatePending = false;
    int m_deferCount = 0;
    Theme::ColorScheme m_pendingColorScheme;
    QBasicTimer m_updateTimer;
    MGConfItem m_gcFontSizeCategory;
    MGConfItem m_gcFontSizeMultiplier; 
    MGConfItem m_gcFontSizeThreshold;
    ThemeSettings m_settings;
    ThemeBackground m_background;
    QScopedPointer<ThemeColors> m_themeColors;
    QStringList m_launcherIconDirectories;

    void updateFontSizes();
    void applyUpdate();
    void processTextChunk(QString &result, QString &remainingText, 
        int matchStart, int matchLength,
        const QString &format) const;

    // Theme parameter handling
    void loadThemeParameters();
    QString themeParam(const QString &defaultValue, const QString &name) const;
    int themeParam(int defaultValue, const QString &name) const;
    qreal themeParam(qreal defaultValue, const QString &name) const;
    template <typename T> T scaledParam(T defaultValue, const QString &name) const;
    void loadCoverSizes();
};

template <typename T>
void ThemeBackground::change(T Values::*member, const T &value)
{
    m_pending.*member = value;
    if (m_values.*member != value)
        m_theme->scheduleUpdate();
}

} // namespace Silica

#endif // SILICATHEME_P_H