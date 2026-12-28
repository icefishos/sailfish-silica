// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_APPLICATIONBACKGROUND_H
#define SAILFISH_SILICA_PLUGIN_APPLICATIONBACKGROUND_H

#include <QObject>
#include <QJSValue>
#include <QUrl>
#include <QColor>
#include <QPointer>
#include <QQmlComponent>
#include <QScopedPointer>

class QQuickWindow;
class DeclarativeWindow;
class WallpaperWindow;

class ApplicationBackground : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QJSValue wallpaper READ wallpaper WRITE setWallpaper NOTIFY wallpaperChanged)
    Q_PROPERTY(QUrl image READ image WRITE setImage NOTIFY imageChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter RESET resetFilter NOTIFY filterChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor RESET resetColor NOTIFY colorChanged)
    Q_PROPERTY(QString material READ material WRITE setMaterial RESET resetMaterial NOTIFY materialChanged)
    Q_PROPERTY(QQmlComponent* _windowComponent READ windowComponent WRITE setWindowComponent NOTIFY windowComponentChanged)
public:
    explicit ApplicationBackground(DeclarativeWindow *window = nullptr);
    ~ApplicationBackground() override;

    QJSValue wallpaper() const { return m_wallpaper; }
    void setWallpaper(const QJSValue &wallpaper);
    QUrl image() const { return m_image; }
    void setImage(const QUrl &image);

    QString filter() const { return m_filter; }
    void setFilter(const QString &filter) { setFilter(filter, true); }
    void resetFilter();
    QColor color() const { return m_color; }
    void setColor(const QColor &color) { setColor(color, true); }
    void resetColor();
    QString material() const { return m_material; }
    void setMaterial(const QString &material) { setMaterial(material, true); }
    void resetMaterial();
    bool hasColor() const { return m_explicitColor; }
    bool hasMaterial() const { return m_explicitMaterial; }

    QQmlComponent* windowComponent() const { return m_windowComponent; }
    void setWindowComponent(QQmlComponent *component);

    void setApplicationWindow(QQuickWindow *window);
    void complete();

Q_SIGNALS:
    void wallpaperChanged();
    void imageChanged();
    void filterChanged();
    void colorChanged();
    void materialChanged();
    void patternChanged();
    void windowComponentChanged();

private:
    void setFilter(const QString &filter, bool isExplicit);
    void setColor(const QColor &color, bool isExplicit);
    void setMaterial(const QString &material, bool isExplicit);
    void updateWindow();
    void createWallpaperWindow();

    DeclarativeWindow *m_window;
    QQuickWindow *m_applicationWindow = nullptr;
    QPointer<QQmlComponent> m_windowComponent;
    QScopedPointer<WallpaperWindow> m_wallpaperWindow;
    QJSValue m_wallpaper;
    QColor m_color;
    QUrl m_image;
    QString m_filter;
    QString m_material;
    bool m_completed = false;
    bool m_explicitFilter = false;
    bool m_explicitColor = false;
    bool m_explicitMaterial = false;
};

#endif // SAILFISH_SILICA_PLUGIN_APPLICATIONBACKGROUND_H
