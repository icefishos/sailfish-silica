#include "silicatheme.h"
#include "linkparser.h"
#include "silicatheme_p.h"
#include "silicascreen.h"
#include "silicathemeiconresolver.h"
#include "themecolors.h"

#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QPair>
#include <QRegularExpression>
#include <QStyleHints>
#include <QTimerEvent>
#include <QtMath>

#include <colorlookup.h>

namespace Silica {

ThemePrivate *ThemePrivate::instance()
{
    // Never deleted: palettes may still use it while the application shuts down.
    static ThemePrivate *instance = new ThemePrivate;
    return instance;
}

ThemeSettings::ThemeSettings(ThemePrivate *theme)
    : MDConfGroup("/desktop/jolla/theme", nullptr, BindProperties)
    , m_theme(theme)
{
}

void ThemeSettings::setColorScheme(int scheme)
{
    m_theme->setConfiguredColorScheme(scheme);
}

ThemeBackground::ThemeBackground(ThemePrivate *theme)
    : MDConfGroup("/desktop/jolla/background/portrait", nullptr, BindProperties)
    , m_theme(theme)
{
    m_pending.appPicture = QUrl::fromLocalFile("/usr/share/themes/sailfish-default/silica/images/wallpaper.jpg");
    m_pending.pattern = QUrl("image://theme/graphic-shader-texture");
    m_pending.material = "glass";
    m_values = m_pending;
}

void ThemeBackground::update()
{
    const auto apply = [this](auto Values::*member, void (ThemePrivate::*changed)()) {
        if (m_values.*member != m_pending.*member) {
            m_values.*member = m_pending.*member;
            emit (m_theme->*changed)();
        }
    };
    apply(&Values::appPicture, &ThemePrivate::backgroundImageChanged);
    apply(&Values::homePicture, &ThemePrivate::homeBackgroundImageChanged);
    apply(&Values::pattern, &ThemePrivate::patternImageChanged);
    apply(&Values::material, &ThemePrivate::backgroundMaterialChanged);
    apply(&Values::filter, &ThemePrivate::wallpaperFilterChanged);
}

ThemePrivate::ThemePrivate()
    : m_colorScheme(Theme::LightOnDark)
    , m_pixelRatio(-1.0)
    , m_fontFamilyHeading("Sail Sans Pro Light")
    , m_fontFamily("Sail Sans Pro Light")
    // GConf items
    , m_pendingColorScheme(Theme::LightOnDark)
    , m_settings(this)
    , m_background(this)
    , m_gcFontSizeCategory("/desktop/jolla/theme/font/sizeCategory")
    , m_gcFontSizeMultiplier("/desktop/jolla/theme/font/sizeMultiplier")
    , m_gcFontSizeThreshold("/desktop/jolla/theme/font/sizeThreshold")
    , m_themeColors(new ThemeColors(this))
    // Font sizes
    , m_fontSizeTiny(20)
    , m_fontSizeExtraSmall(24)
    , m_fontSizeSmall(28)
    , m_fontSizeMedium(32)
    , m_fontSizeLarge(40)
    , m_fontSizeExtraLarge(50)
    , m_fontSizeHuge(64)
    // Base font sizes
    , m_fontSizeTinyBase(20)
    , m_fontSizeExtraSmallBase(24)
    , m_fontSizeSmallBase(28)
    , m_fontSizeMediumBase(32)
    , m_fontSizeLargeBase(40)
    , m_fontSizeExtraLargeBase(50)
    , m_fontSizeHugeBase(64)
    // Item sizes
    , m_itemSizeExtraSmall(70)
    , m_itemSizeSmall(80)
    , m_itemSizeMedium(100)
    , m_itemSizeLarge(110)
    , m_itemSizeExtraLarge(135)
    , m_itemSizeHuge(180)
    // Icon sizes
    , m_iconSizeExtraSmall(24)
    , m_iconSizeSmall(32)
    , m_iconSizeSmallPlus(48)
    , m_iconSizeMedium(64)
    , m_iconSizeLarge(96)
    , m_iconSizeExtraLarge(128)
    , m_iconSizeLauncher(86)
    // Button widths
    , m_buttonWidthExtraSmall(148)
    , m_buttonWidthSmall(234)
    , m_buttonWidthMedium(292)
    , m_buttonWidthLarge(444)
    // Cover sizes
    , m_coverSizeSmall(148, 237)
    , m_coverSizeLarge(234, 374)
    // Padding values
    , m_paddingSmall(6)
    , m_paddingMedium(12)
    , m_paddingLarge(24)
    // Line and margins
    , m_lineWidth(2)
    , m_horizontalPageMargin(24)  // Same as paddingLarge
    // Animation and physics
    , m_flickDeceleration(1500)
    , m_maximumFlickVelocity(7500)
    , m_pageStackIndicatorWidth(37)
    , m_highlightBackgroundOpacity(0.3)
    , m_minimumPressHighlightTime(64)
    // Opacity values
    , m_opacityFaint(0.2)
    , m_opacityLow(0.4)
    , m_opacityHigh(0.6)
    , m_opacityOverlay(0.8)
    // Static primary colors
    , m_lightPrimaryColor(255, 255, 255)
    , m_lightSecondaryColor(186, 186, 186)
    , m_darkPrimaryColor(0, 0, 0)
    , m_darkSecondaryColor(69, 69, 69)
{
    QObject::connect(&m_gcFontSizeCategory, &MGConfItem::valueChanged,
                    this, &ThemePrivate::updateFontSizes);
    QObject::connect(&m_gcFontSizeMultiplier, &MGConfItem::valueChanged,
                    this, &ThemePrivate::updateFontSizes);
    QObject::connect(&m_gcFontSizeThreshold, &MGConfItem::valueChanged,
                    this, &ThemePrivate::updateFontSizes);

    m_settings.resolveMetaObject();
    m_themeColors->resolveMetaObject();
    m_background.resolveMetaObject();
    applyUpdate();

    // Load auto-scale configuration
    MGConfItem autoScaleConfiguration("/desktop/sailfish/silica/auto_scale_values");
    if (autoScaleConfiguration.value().isValid()) {
        m_autoScaleThemeConfValue = autoScaleConfiguration.value().toBool();
    }

    MGConfItem ratioConfiguration("/desktop/sailfish/silica/theme_pixel_ratio");
    if (ratioConfiguration.value().isValid()) {
        m_pixelRatio = ratioConfiguration.value().toFloat();
        if (m_pixelRatio <= 0.0) {
            qWarning() << "Invalid pixel ratio defined. Check your device configuration!";
        }
    } else {
        qWarning() << "No pixel ratio defined. Check your device configuration!";
    }

    // Set default pixel ratio if needed
    if (m_pixelRatio <= 0.0) {
        qWarning() << "Defaulting to pixel ratio 1.0";
        m_pixelRatio = 1.0;
    }

    // Load theme parameters
    loadThemeParameters();

    // Set default font
    QFont standardFont(m_fontFamily);
    standardFont.setPixelSize(m_fontSizeMedium);
    QGuiApplication::setFont(standardFont);

    updateFontSizes();
}


void ThemePrivate::setConfiguredColorScheme(int scheme)
{
    if (m_explicitColorScheme)
        return;
    if (scheme != Theme::LightOnDark && scheme != Theme::DarkOnLight) {
        qWarning() << "Invalid color scheme defined:" << scheme;
        scheme = Theme::LightOnDark;
    }
    if (m_pendingColorScheme != scheme) {
        m_pendingColorScheme = Theme::ColorScheme(scheme);
        scheduleUpdate();
    }
}

void ThemePrivate::setColorScheme(Theme::ColorScheme scheme)
{
    m_explicitColorScheme = true;
    m_themeColors->setColor(ColorIndex::Primary, ThemeColors::colorForScheme(ColorIndex::Primary, scheme, QColor()));
    m_themeColors->setColor(ColorIndex::Secondary, ThemeColors::colorForScheme(ColorIndex::Secondary, scheme, QColor()));

    // The scheme itself does not wait for the colours.
    if (m_colorScheme != scheme) {
        m_colorScheme = m_pendingColorScheme = scheme;
        emit colorSchemeChanged();
        scheduleUpdate();
    }
}

void ThemePrivate::scheduleUpdate()
{
    if (m_updatePending)
        return;
    m_updatePending = true;
    emit ambienceAboutToChange();
    if (m_updatePending && m_deferCount == 0)
        m_updateTimer.start(1, this);
}

void ThemePrivate::deferUpdates()
{
    ++m_deferCount;
    m_updateTimer.stop();
}

void ThemePrivate::releaseUpdates()
{
    if (--m_deferCount == 0 && m_updatePending)
        applyUpdate();
}

void ThemePrivate::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_updateTimer.timerId())
        applyUpdate();
}

void ThemePrivate::applyUpdate()
{
    m_updateTimer.stop();
    m_updatePending = false;
    if (m_colorScheme != m_pendingColorScheme) {
        m_colorScheme = m_pendingColorScheme;
        emit colorSchemeChanged();
    }
    m_themeColors->update();
    m_background.update();
}

static QVariant themeConfiguration(const QString &name)
{
    return MGConfItem(QStringLiteral("/desktop/sailfish/silica/") + name).value();
}

template <typename T>
static bool readThemeParam(const QString &name, T *result)
{
    const QVariant value = themeConfiguration(name);
    if (!value.isValid())
        return false;
    if (!value.canConvert<T>()) {
        qWarning() << "Invalid theme parameter defined:" << name;
        return false;
    }
    *result = value.value<T>();
    return true;
}

static int even(qreal value)
{
    return 2 * qRound(value * 0.5);
}

// Defaults follow the pixel ratio, configured values only if the configuration asks for it.
template <typename T>
T ThemePrivate::scaledParam(T defaultValue, const QString &name) const
{
    T value = defaultValue;
    const bool configured = readThemeParam(name, &value);
    if (m_pixelRatio == 1.0 || (configured && value > 0 && !m_autoScaleThemeConfValue))
        return value;
    return even((value > 0 ? value : defaultValue) * m_pixelRatio);
}

QString ThemePrivate::themeParam(const QString &defaultValue, const QString &name) const
{
    QString value = defaultValue;
    readThemeParam(name, &value);
    return value;
}

int ThemePrivate::themeParam(int defaultValue, const QString &name) const
{
    return scaledParam(defaultValue, name);
}

qreal ThemePrivate::themeParam(qreal defaultValue, const QString &name) const
{
    return scaledParam(defaultValue, name);
}

void ThemePrivate::loadThemeParameters()
{
    m_fontFamily = themeParam(m_fontFamily, "font_family");
    m_fontFamilyHeading = themeParam(m_fontFamilyHeading, "font_family_heading");

    m_fontSizeTinyBase = themeParam(m_fontSizeTinyBase, "font_size_tiny");
    m_fontSizeExtraSmallBase = themeParam(m_fontSizeExtraSmallBase, "font_size_extra_small");
    m_fontSizeSmallBase = themeParam(m_fontSizeSmallBase, "font_size_small");
    m_fontSizeMediumBase = themeParam(m_fontSizeMediumBase, "font_size_medium");
    m_fontSizeLargeBase = themeParam(m_fontSizeLargeBase, "font_size_large");
    m_fontSizeExtraLargeBase = themeParam(m_fontSizeExtraLargeBase, "font_size_extra_large");
    m_fontSizeHugeBase = themeParam(m_fontSizeHugeBase, "font_size_huge");

    m_itemSizeExtraSmall = themeParam(m_itemSizeExtraSmall, "item_size_extra_small");
    m_itemSizeSmall = themeParam(m_itemSizeSmall, "item_size_small");
    m_itemSizeMedium = themeParam(m_itemSizeMedium, "item_size_medium");
    m_itemSizeLarge = themeParam(m_itemSizeLarge, "item_size_large");
    m_itemSizeExtraLarge = themeParam(m_itemSizeExtraLarge, "item_size_extra_large");
    m_itemSizeHuge = themeParam(m_itemSizeHuge, "item_size_huge");

    m_iconSizeExtraSmall = themeParam(m_iconSizeExtraSmall, "icon_size_extra_small");
    m_iconSizeSmall = themeParam(m_iconSizeSmall, "icon_size_small");
    m_iconSizeSmallPlus = themeParam(m_iconSizeSmallPlus, "icon_size_small_plus");
    m_iconSizeMedium = themeParam(m_iconSizeMedium, "icon_size_medium");
    m_iconSizeLarge = themeParam(m_iconSizeLarge, "icon_size_large");
    m_iconSizeExtraLarge = themeParam(m_iconSizeExtraLarge, "icon_size_extra_large");

    const int iconSizeLauncher = themeParam(0, "icon_size_launcher");
    if (iconSizeLauncher > 0) {
        m_iconSizeLauncher = iconSizeLauncher;
    } else {
        QImageReader launcherIcon(ThemeIconResolver(m_pixelRatio).resolvePath("icon-launcher-default", m_colorScheme));
        if (!launcherIcon.canRead() || launcherIcon.size().width() == 0) {
            m_iconSizeLauncher = even(m_iconSizeLauncher * m_pixelRatio);
            qWarning() << "Failed to fetch the default launcher icon";
        } else {
            m_iconSizeLauncher = launcherIcon.size().width();
        }
    }

    m_paddingSmall = themeParam(m_paddingSmall, "padding_small");
    m_paddingMedium = 2 * m_paddingSmall;
    m_paddingLarge = 4 * m_paddingSmall;
    m_lineWidth = themeParam(m_lineWidth, "line_width");

    const bool largeScreen = Screen::instance()->sizeCategory() > Screen::Medium;
    const int screenWidth = Screen::instance()->width();

    const int horizontalPageMargin = themeParam(0, "horizontal_page_margin");
    if (horizontalPageMargin != 0)
        m_horizontalPageMargin = horizontalPageMargin;
    else if (largeScreen)
        m_horizontalPageMargin = 2 * m_paddingLarge;
    else
        m_horizontalPageMargin = even(m_horizontalPageMargin * Screen::instance()->widthRatio());

    // On a small screen two or three buttons fill the width between the margins.
    if (largeScreen) {
        m_buttonWidthSmall = themeParam(m_buttonWidthSmall, "button_width_small");
        m_buttonWidthExtraSmall = themeParam(m_buttonWidthExtraSmall, "button_width_extra_small");
    } else {
        m_buttonWidthSmall = themeParam(0, "button_width_small");
        if (m_buttonWidthSmall == 0)
            m_buttonWidthSmall = qFloor((screenWidth - 2 * m_horizontalPageMargin - m_paddingLarge) / 2);
        m_buttonWidthExtraSmall = themeParam(0, "button_width_extra_small");
        if (m_buttonWidthExtraSmall == 0)
            m_buttonWidthExtraSmall = qFloor((screenWidth - 2 * m_horizontalPageMargin - 2 * m_paddingLarge) / 3);
    }

    loadCoverSizes();

    m_buttonWidthMedium = themeParam(m_buttonWidthMedium, "button_width_medium");
    m_buttonWidthLarge = themeParam(m_buttonWidthLarge, "button_width_large");
    if (!largeScreen) {
        m_buttonWidthMedium = qMax(m_buttonWidthMedium, m_buttonWidthSmall + 2 * m_paddingLarge);
        m_buttonWidthLarge = qMax(m_buttonWidthLarge, m_buttonWidthSmall + 4 * m_paddingLarge);
    }

    m_pageStackIndicatorWidth = themeParam(qreal(m_pageStackIndicatorWidth), "page_stack_indicator_width");
    m_flickDeceleration = themeParam(m_flickDeceleration, "flick_deceleration");
    m_maximumFlickVelocity = themeParam(m_maximumFlickVelocity, "maximum_flickVelocity");
}

// Two large covers or three small ones fit next to each other on a small screen.
void ThemePrivate::loadCoverSizes()
{
    const int screenWidth = Screen::instance()->width();

    if (Screen::instance()->sizeCategory() <= Screen::Medium) {
        const qreal aspect = qreal(m_coverSizeSmall.height()) / m_coverSizeSmall.width();
        const int available = screenWidth - 2 * int(m_paddingSmall + m_paddingLarge);
        m_coverSizeSmall.setWidth(even((available - 2 * m_paddingLarge) / 3));
        m_coverSizeLarge.setWidth(even((available - m_paddingLarge) / 2));
        m_coverSizeSmall.setHeight(even(m_coverSizeSmall.width() * aspect));
        m_coverSizeLarge.setHeight(even(m_coverSizeLarge.width() * aspect));
        return;
    }

    const auto scaled = [this](const QSize &size) {
        return QSize(even(size.width() * m_pixelRatio), even(size.height() * m_pixelRatio));
    };
    const int height = even((screenWidth - int(5 * m_paddingLarge) - int(m_paddingLarge * 3.333)
                             - int(m_horizontalPageMargin)) / 2);
    if (m_coverSizeLarge.height() < height)
        m_coverSizeLarge = QSize(even(qreal(height) * m_coverSizeLarge.width() / m_coverSizeLarge.height()), height);
    else
        m_coverSizeLarge = scaled(m_coverSizeLarge);
    m_coverSizeSmall = scaled(m_coverSizeSmall);
}

void ThemePrivate::processTextChunk(QString &result, QString &remainingText,
                                  int matchStart, int matchLength,
                                  const QString &format) const
{
    // Add text before match
    if (matchStart > 0) {
        result.append(remainingText.left(matchStart).toHtmlEscaped());
    }

    // Add highlighted match
    QString match = remainingText.mid(matchStart, matchLength);
    result.append(format.arg(match.toHtmlEscaped()));

    // Update remaining text
    remainingText = remainingText.mid(matchStart + matchLength);
}

QString ThemePrivate::highlightText(const QString &text, const QVariant &pattern, const QColor &color) const
{
    if (text.isEmpty() || !pattern.isValid()) {
        return text.toHtmlEscaped();
    }

    QString result;
    QString remainingText = text;
    QString format = "<font color=\"%1\">%2</font>";
    format = format.arg(color.name());

    while (!remainingText.isEmpty()) {
        int matchStart = -1;
        int matchLength = 0;

        if (pattern.type() == QVariant::RegExp) {
            QRegExp rx = pattern.toRegExp();
            matchStart = rx.indexIn(remainingText);
            if (matchStart >= 0) {
                matchLength = rx.matchedLength();
            }
        }
        else if (pattern.type() == QVariant::RegularExpression) {
            QRegularExpression re = pattern.toRegularExpression();
            QRegularExpressionMatch match = re.match(remainingText);
            if (match.hasMatch()) {
                matchStart = match.capturedStart();
                matchLength = match.capturedLength();
            }
        }
        else {
            QString pat = pattern.toString();
            if (!pat.isEmpty()) {
                matchStart = remainingText.indexOf(pat, 0, Qt::CaseInsensitive);
                if (matchStart >= 0) {
                    matchLength = pat.length();
                }
            }
        }

        if (matchStart < 0) {
            // No more matches - add remaining text and break
            result.append(remainingText.toHtmlEscaped());
            break;
        }

        processTextChunk(result, remainingText, matchStart, matchLength, format);
    }

    return result;
}

void ThemePrivate::updateFontSizes()
{
    // Get config values with empty/invalid checks
    QString category = m_gcFontSizeCategory.value().toString();
    double fontSizeMultiplier = 1.0;
    int fontSizeThreshold = 0;

    if (m_gcFontSizeMultiplier.value().isValid()) {
        fontSizeMultiplier = m_gcFontSizeMultiplier.value().toDouble();
    }

    if (m_gcFontSizeThreshold.value().isValid()) {
        fontSizeThreshold = m_gcFontSizeThreshold.value().toInt();
    }

    // Adjust base multiplier based on category
    if (!category.isEmpty()) {
        if (category == QLatin1String("normal")) {
            fontSizeMultiplier = 1.0;
        } else if (category == QLatin1String("large")) {
            fontSizeMultiplier = 1.12;
        } else if (category == QLatin1String("huge")) {
            fontSizeMultiplier = 1.25;
        } else {
            qWarning() << "Invalid font size category defined:" << category;
        }
    }

    // Only apply changes if multiplier is valid
    if (fontSizeMultiplier > 0.0) {
        // Apply base multiplier to smaller sizes
        m_fontSizeTiny = qRound(m_fontSizeTinyBase * fontSizeMultiplier);
        m_fontSizeExtraSmall = qRound(m_fontSizeExtraSmallBase * fontSizeMultiplier);
        m_fontSizeSmall = qRound(m_fontSizeSmallBase * fontSizeMultiplier);
        m_fontSizeMedium = qRound(m_fontSizeMediumBase * fontSizeMultiplier);

        // Progressively reduce the scaling effect for larger sizes
        if (fontSizeMultiplier > 1.0) {
            fontSizeMultiplier = 1.0 + 0.7*(fontSizeMultiplier - 1.0);
        }
        m_fontSizeLarge = qRound(m_fontSizeLargeBase * fontSizeMultiplier);

        if (fontSizeMultiplier > 1.0) {
            fontSizeMultiplier = 1.0 + 0.7*(fontSizeMultiplier - 1.0);
        }
        m_fontSizeExtraLarge = qRound(m_fontSizeExtraLargeBase * fontSizeMultiplier);

        if (fontSizeMultiplier > 1.0) {
            fontSizeMultiplier = 1.0 + 0.7*(fontSizeMultiplier - 1.0);
        }
        m_fontSizeHuge = qRound(m_fontSizeHugeBase * fontSizeMultiplier);
    }

    // Apply threshold constraints if set
    if (fontSizeThreshold > 0) {
        m_fontSizeTiny = qMin(fontSizeThreshold, m_fontSizeTiny);
        m_fontSizeExtraSmall = qMin(fontSizeThreshold, m_fontSizeExtraSmall);
        m_fontSizeSmall = qMin(fontSizeThreshold, m_fontSizeSmall);
        m_fontSizeMedium = qMin(fontSizeThreshold, m_fontSizeMedium);
        m_fontSizeLarge = qMin(fontSizeThreshold, m_fontSizeLarge);
        m_fontSizeExtraLarge = qMin(fontSizeThreshold, m_fontSizeExtraLarge);
        m_fontSizeHuge = qMin(fontSizeThreshold, m_fontSizeHuge);
    }

    // Emit change signals
    emit fontSizeTinyChanged();
    emit fontSizeExtraSmallChanged();
    emit fontSizeSmallChanged();
    emit fontSizeMediumChanged();
    emit fontSizeLargeChanged();
    emit fontSizeExtraLargeChanged();
    emit fontSizeHugeChanged();
}

QStringList ThemePrivate::launcherIconDirectories()
{
    if (m_launcherIconDirectories.isEmpty()) {
        // Add apkd directory first
        m_launcherIconDirectories.append(QLatin1String("/var/lib/apkd/"));

        // Base directory for hicolor icons
        QDir iconDir("/usr/share/icons/hicolor");
        QRegularExpression sizeRegex("^(\\d+)x(?:\\d+)$");

        // Get list of icon directories
        QStringList dirs = iconDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);

        // Store directories sorted by distance from launcher icon size
        QList<QPair<int, QString>> sortedDirs;

        // Parse each directory
        for (const QString& dir : dirs) {
            QRegularExpressionMatch match = sizeRegex.match(dir);
            if (match.hasMatch()) {
                int size = match.captured(1).toInt();
                int distance = size - m_iconSizeLauncher;
                QString path = iconDir.absoluteFilePath(dir) + "/apps/";

                // Insert keeping sorted by distance from launcher size
                int i;
                for(i = 0; i < sortedDirs.size(); i++) {
                    const int curDist = sortedDirs[i].first;
                    if ((distance >= -1 && distance < curDist) ||
                        (distance < -1 && distance > curDist)) {
                        sortedDirs.insert(i, qMakePair(distance, path));
                        break;
                    }
                }
                if (i == sortedDirs.size()) {
                    sortedDirs.append(qMakePair(distance, path));
                }
            }
        }

        // Build final list preserving the sort order
        for (const auto& dir : sortedDirs) {
            m_launcherIconDirectories << dir.second;
        }
    }

    return m_launcherIconDirectories;
}

static Theme *s_instance = nullptr;

Theme *Theme::instance()
{
    if (!s_instance) {
        s_instance = new Theme();
    }
    return s_instance;
}

Theme::Theme(QObject *parent)
    : QObject(parent)
    , m_private(ThemePrivate::instance())
{
    // Connect font size change signals
    connect(m_private, &ThemePrivate::fontSizeTinyChanged,
            this, &Theme::fontSizeTinyChanged);
    connect(m_private, &ThemePrivate::fontSizeExtraSmallChanged,
            this, &Theme::fontSizeExtraSmallChanged);
    connect(m_private, &ThemePrivate::fontSizeSmallChanged,
            this, &Theme::fontSizeSmallChanged);
    connect(m_private, &ThemePrivate::fontSizeMediumChanged,
            this, &Theme::fontSizeMediumChanged);
    connect(m_private, &ThemePrivate::fontSizeLargeChanged,
            this, &Theme::fontSizeLargeChanged);
    connect(m_private, &ThemePrivate::fontSizeExtraLargeChanged,
            this, &Theme::fontSizeExtraLargeChanged);
    connect(m_private, &ThemePrivate::fontSizeHugeChanged,
            this, &Theme::fontSizeHugeChanged);

    connect(m_private, &ThemePrivate::colorSchemeChanged, this, &Theme::colorSchemeChanged);
    connect(m_private, &ThemePrivate::backgroundImageChanged, this, &Theme::backgroundImageChanged);
    connect(m_private, &ThemePrivate::homeBackgroundImageChanged, this, &Theme::homeBackgroundImageChanged);
    connect(m_private, &ThemePrivate::patternImageChanged, this, &Theme::patternImageChanged);
    connect(m_private, &ThemePrivate::backgroundMaterialChanged, this, &Theme::backgroundMaterialChanged);
    connect(m_private, &ThemePrivate::wallpaperFilterChanged, this, &Theme::wallpaperFilterChanged);
    connect(m_private, &ThemePrivate::colorChanged, this, [this](int index) {
        static void (Theme::* const signalOf[])() = {
            &Theme::primaryColorChanged,
            &Theme::secondaryColorChanged,
            &Theme::highlightColorChanged,
            &Theme::secondaryHighlightColorChanged,
            &Theme::highlightBackgroundColorChanged,
            &Theme::highlightDimmerColorChanged,
            &Theme::overlayBackgroundColorChanged,
            &Theme::backgroundGlowColorChanged,
            &Theme::errorColorChanged,
            &Theme::wallpaperOverlayColorChanged,
            &Theme::coverOverlayColorChanged
        };
        emit (this->*signalOf[index])();
    });
}

Theme::~Theme()
{
}

qreal Theme::pixelRatio() const
{
    return m_private->m_pixelRatio;
}

Theme::ColorScheme Theme::colorScheme() const
{
    return m_private->m_colorScheme;
}

void Theme::setColorScheme(ColorScheme colorScheme)
{
    m_private->setColorScheme(colorScheme);
}

// Basic property getters
QString Theme::fontFamilyHeading() const { return m_private->m_fontFamilyHeading; }
QString Theme::fontFamily() const { return m_private->m_fontFamily; }
QColor Theme::highlightColor() const { return m_private->themeColors()->color(ColorIndex::Highlight); }
QColor Theme::highlightBackgroundColor() const { return m_private->themeColors()->color(ColorIndex::HighlightBackground); }
QColor Theme::highlightDimmerColor() const { return m_private->themeColors()->color(ColorIndex::HighlightDimmer); }
QColor Theme::primaryColor() const { return m_private->themeColors()->color(ColorIndex::Primary); }
QColor Theme::secondaryColor() const { return m_private->themeColors()->color(ColorIndex::Secondary); }
QColor Theme::overlayBackgroundColor() const { return m_private->themeColors()->color(ColorIndex::OverlayBackground); }
QColor Theme::secondaryHighlightColor() const { return m_private->themeColors()->color(ColorIndex::SecondaryHighlight); }
QColor Theme::backgroundGlowColor() const { return m_private->themeColors()->color(ColorIndex::BackgroundGlow); }
QColor Theme::errorColor() const { return m_private->themeColors()->color(ColorIndex::Error); }
QColor Theme::wallpaperOverlayColor() const { return m_private->themeColors()->color(ColorIndex::WallpaperOverlay); }
QColor Theme::coverOverlayColor() const { return m_private->themeColors()->color(ColorIndex::CoverOverlay); }
QUrl Theme::backgroundImage() const { return m_private->background().appPicture; }
QUrl Theme::homeBackgroundImage() const { return m_private->background().homePicture; }
QUrl Theme::patternImage() const { return m_private->background().pattern; }
QString Theme::backgroundMaterial() const { return m_private->background().material; }
QString Theme::wallpaperFilter() const { return m_private->background().filter; }

// Font size getters
int Theme::fontSizeTiny() const { return m_private->m_fontSizeTiny; }
int Theme::fontSizeExtraSmall() const { return m_private->m_fontSizeExtraSmall; }
int Theme::fontSizeSmall() const { return m_private->m_fontSizeSmall; }
int Theme::fontSizeMedium() const { return m_private->m_fontSizeMedium; }
int Theme::fontSizeLarge() const { return m_private->m_fontSizeLarge; }
int Theme::fontSizeExtraLarge() const { return m_private->m_fontSizeExtraLarge; }
int Theme::fontSizeHuge() const { return m_private->m_fontSizeHuge; }

// Base font sizes
int Theme::fontSizeTinyBase() const { return m_private->m_fontSizeTinyBase; }
int Theme::fontSizeExtraSmallBase() const { return m_private->m_fontSizeExtraSmallBase; }
int Theme::fontSizeSmallBase() const { return m_private->m_fontSizeSmallBase; }
int Theme::fontSizeMediumBase() const { return m_private->m_fontSizeMediumBase; }
int Theme::fontSizeLargeBase() const { return m_private->m_fontSizeLargeBase; }
int Theme::fontSizeExtraLargeBase() const { return m_private->m_fontSizeExtraLargeBase; }
int Theme::fontSizeHugeBase() const { return m_private->m_fontSizeHugeBase; }

// Item sizes
qreal Theme::itemSizeExtraSmall() const { return m_private->m_itemSizeExtraSmall; }
qreal Theme::itemSizeSmall() const { return m_private->m_itemSizeSmall; }
qreal Theme::itemSizeMedium() const { return m_private->m_itemSizeMedium; }
qreal Theme::itemSizeLarge() const { return m_private->m_itemSizeLarge; }
qreal Theme::itemSizeExtraLarge() const { return m_private->m_itemSizeExtraLarge; }
qreal Theme::itemSizeHuge() const { return m_private->m_itemSizeHuge; }

// Icon sizes
qreal Theme::iconSizeExtraSmall() const { return m_private->m_iconSizeExtraSmall; }
qreal Theme::iconSizeSmall() const { return m_private->m_iconSizeSmall; }
qreal Theme::iconSizeSmallPlus() const { return m_private->m_iconSizeSmallPlus; }
qreal Theme::iconSizeMedium() const { return m_private->m_iconSizeMedium; }
qreal Theme::iconSizeLarge() const { return m_private->m_iconSizeLarge; }
qreal Theme::iconSizeExtraLarge() const { return m_private->m_iconSizeExtraLarge; }
qreal Theme::iconSizeLauncher() const { return m_private->m_iconSizeLauncher; }

// Button widths
qreal Theme::buttonWidthTiny() const { return m_private->m_itemSizeExtraSmall; }
qreal Theme::buttonWidthExtraSmall() const { return m_private->m_buttonWidthExtraSmall; }
qreal Theme::buttonWidthSmall() const { return m_private->m_buttonWidthSmall; }
qreal Theme::buttonWidthMedium() const { return m_private->m_buttonWidthMedium; }
qreal Theme::buttonWidthLarge() const { return m_private->m_buttonWidthLarge; }

// Cover sizes
QSize Theme::coverSizeSmall() const { return m_private->m_coverSizeSmall; }
QSize Theme::coverSizeLarge() const { return m_private->m_coverSizeLarge; }

// Padding values
qreal Theme::paddingSmall() const { return m_private->m_paddingSmall; }
qreal Theme::paddingMedium() const { return m_private->m_paddingMedium; }
qreal Theme::paddingLarge() const { return m_private->m_paddingLarge; }

// Line and margins
qreal Theme::lineWidth() const { return m_private->m_lineWidth; }
qreal Theme::horizontalPageMargin() const { return m_private->m_horizontalPageMargin; }

// Animation and physics related
qreal Theme::flickDeceleration() const { return m_private->m_flickDeceleration; }
qreal Theme::maximumFlickVelocity() const { return m_private->m_maximumFlickVelocity; }
float Theme::pageStackIndicatorWidth() const { return m_private->m_pageStackIndicatorWidth; }
float Theme::highlightBackgroundOpacity() const { return m_private->m_highlightBackgroundOpacity; }
int Theme::startDragDistance() const { return QGuiApplication::styleHints()->startDragDistance(); }
int Theme::minimumPressHighlightTime() const { return m_private->m_minimumPressHighlightTime; }

// Opacity values
qreal Theme::opacityFaint() const { return m_private->m_opacityFaint; }
qreal Theme::opacityLow() const { return m_private->m_opacityLow; }
qreal Theme::opacityHigh() const { return m_private->m_opacityHigh; }
qreal Theme::opacityOverlay() const { return m_private->m_opacityOverlay; }

// Theme colors
QColor Theme::lightPrimaryColor() const { return m_private->m_lightPrimaryColor; }
QColor Theme::lightSecondaryColor() const { return m_private->m_lightSecondaryColor; }
QColor Theme::darkPrimaryColor() const { return m_private->m_darkPrimaryColor; }
QColor Theme::darkSecondaryColor() const { return m_private->m_darkSecondaryColor; }

QStringList Theme::launcherIconDirectories()
{
    return m_private->launcherIconDirectories();
}

QColor Theme::highlightFromColor(const QColor &color, ColorScheme scheme)
{
    // Saturation and brightness allowed for each hue.
    static const ColorLookup lightOnDark(QVector<QColor> { QColor::fromHsv(210, 127, 255),
                                                           QColor::fromHsv(210, 102, 255),
                                                           QColor::fromHsv(270, 127, 255) });
    static const ColorLookup darkOnLight(QVector<QColor> { QColor::fromHsv(210, 255, 153) });

    return (scheme == DarkOnLight ? darkOnLight : lightOnDark).remap(color);
}

QColor Theme::secondaryHighlightFromColor(const QColor &color, ColorScheme scheme)
{
    const int base = scheme == DarkOnLight ? 58 : 0;
    QColor result = highlightFromColor(color, scheme).toRgb();
    result.setRed(base + 197 * color.red() / 255);
    result.setGreen(base + 197 * color.green() / 255);
    result.setBlue(base + 197 * color.blue() / 255);
    return result;
}

QColor Theme::highlightBackgroundFromColor(const QColor &color, ColorScheme scheme)
{
    return QColor::fromHsvF(color.hueF(), 1.0, scheme == DarkOnLight ? 1.0 : 0.9).toRgb();
}

QColor Theme::highlightDimmerFromColor(const QColor &color, ColorScheme scheme)
{
    return (scheme == DarkOnLight ? QColor::fromHsvF(color.hueF(), 0.6, 0.9)
                                  : QColor::fromHsvF(color.hueF(), 1.0, 0.2)).toRgb();
}

QString Theme::_encodeTextLinks(const QString &text, bool shortenUrl)
{
    return encodeTextLinks(text, shortenUrl);
}

void Theme::_setHighlightColor(QColor color)
{
    m_private->themeColors()->setColor(ColorIndex::Highlight, color);
}

QString Theme::highlightText(const QString &text, const QVariant &pattern, const QColor &color)
{
    return m_private->highlightText(text, pattern, color);
}

QColor Theme::rgba(QColor color, qreal opacity) const
{
    QColor result(color);
    result.setAlphaF(opacity);
    return result;
}

QColor Theme::presenceColor(PresenceMode presenceMode) const
{
    switch (presenceMode) {
    case PresenceAvailable:
        return QColor("#00ff23");  // Bright green for active status
    case PresenceAway:
        return QColor("#ffa600");  // Orange for away status
    case PresenceBusy:
        return QColor("#ff0f00");  // Red for busy/do not disturb
    default:
        return QColor("#999999");  // Gray for offline/unknown status
    }
}

QString Theme::iconForMimeType(QString mimeType) const
{
    static QHash<QString,QString> mimeIconMap = {
        // Android packages
        { "application/vnd.android.package-archive", "apk" },

        // Archives
        { "application/x-7z-compressed", "archive-folder" },
        { "application/x-bzip-compressed-tar", "archive-folder" },
        { "application/x-compressed-tar", "archive-folder" },
        { "application/x-java-archive", "archive-folder" },
        { "application/x-tar", "archive-folder" },
        { "application/x-xz-compressed-tar", "archive-folder" },
        { "application/zip", "archive-folder" },
        { "application/vnd.comicbook+zip", "archive-folder" },

        // Folders
        { "inode/directory", "folder" },

        // Formatted documents
        { "application/msword", "formatted" },
        { "application/rtf", "formatted" },
        { "application/vnd.ms-works", "formatted" },
        { "application/vnd.oasis.opendocument.text", "formatted" },
        { "application/vnd.oasis.opendocument.text-master", "formatted" },
        { "application/vnd.oasis.opendocument.text-template", "formatted" },
        { "application/vnd.openxmlformats-officedocument.wordprocessingml.document", "formatted" },
        { "application/vnd.openxmlformats-officedocument.wordprocessingml.template", "formatted" },
        { "application/x-iwork-pages-sffpages", "formatted" },
        { "application/x-mswrite", "formatted" },

        // Notes
        { "text/plain", "note" },
        { "text/x-vnote", "note" },

        // PDF documents
        { "application/pdf", "pdf" },

        // Presentations
        { "application/vnd.ms-powerpoint", "presentation" },
        { "application/vnd.oasis.opendocument.presentation", "presentation" },
        { "application/vnd.oasis.opendocument.presentation-template", "presentation" },
        { "application/vnd.openxmlformats-officedocument.presentationml.presentation", "presentation" },
        { "application/vnd.openxmlformats-officedocument.presentationml.template", "presentation" },
        { "application/x-iwork-keynote-sffkey", "presentation" },
        { "application/x-kpresenter", "presentation" },

        // RPM packages
        { "application/x-rpm", "rpm" },

        // Spreadsheets
        { "application/vnd.ms-excel", "spreadsheet" },
        { "application/vnd.oasis.opendocument.spreadsheet", "spreadsheet" },
        { "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet", "spreadsheet" },
        { "application/vnd.openxmlformats-officedocument.spreadsheetml.template", "spreadsheet" },
        { "application/x-iwork-numbers-sffnumbers", "spreadsheet" },
        { "application/x-kspread", "spreadsheet" },
        { "text/csv", "spreadsheet" },

        // Contact cards
        { "text/vcard", "vcard" },
        { "text/x-vcard", "vcard" }
    };

    QString iconType;

    // First check exact matches
    if (mimeIconMap.contains(mimeType)) {
        iconType = mimeIconMap.value(mimeType);
    }
    // Then check mime type categories
    else if (mimeType.startsWith("audio/")) {
        iconType = "audio";
    }
    else if (mimeType.startsWith("image/")) {
        iconType = "image";
    }
    else if (mimeType.startsWith("video/")) {
        iconType = "video";
    }
    else {
        iconType = "other";
    }

    return QLatin1String("image://theme/icon-m-file-") + iconType;
}

qreal Theme::dp(qreal size) const
{
    return size * m_private->m_pixelRatio;
}

} // namespace Silica
