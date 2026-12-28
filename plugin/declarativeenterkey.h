// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVEENTERKEY_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVEENTERKEY_H

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QString>
#include <QUrl>
#include <qqml.h>

// Describes the enter key of the on-screen keyboard for a text item.
class DeclarativeEnterKey : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QUrl iconSource READ iconSource WRITE setIconSource NOTIFY iconSourceChanged)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(bool highlighted READ highlighted WRITE setHighlighted NOTIFY highlightedChanged)

public:
    explicit DeclarativeEnterKey(QObject *parent = nullptr);

    QUrl iconSource() const;
    void setIconSource(const QUrl &source);
    QString text() const;
    void setText(const QString &text);
    bool enabled() const;
    void setEnabled(bool enabled);
    bool highlighted() const;
    void setHighlighted(bool highlighted);

    static DeclarativeEnterKey *qmlAttachedProperties(QObject *obj);

Q_SIGNALS:
    void clicked();
    void iconSourceChanged();
    void textChanged();
    void enabledChanged();
    void highlightedChanged();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void updateFilter();

    QPointer<QQuickItem> m_editor;
};

QML_DECLARE_TYPEINFO(DeclarativeEnterKey, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVEENTERKEY_H
