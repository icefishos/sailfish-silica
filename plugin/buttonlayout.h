// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_BUTTONLAYOUT_H
#define SAILFISH_SILICA_PLUGIN_BUTTONLAYOUT_H

#include <QPointer>
#include <QQuickItem>

class ButtonLayoutAttached;

// Puts buttons of the same width in centred rows.
class ButtonLayout : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(qreal rowSpacing READ rowSpacing WRITE setRowSpacing NOTIFY rowSpacingChanged)
    Q_PROPERTY(qreal columnSpacing READ columnSpacing WRITE setColumnSpacing NOTIFY columnSpacingChanged)
    Q_PROPERTY(qreal preferredWidth READ preferredWidth WRITE setPreferredWidth NOTIFY preferredWidthChanged)

public:
    explicit ButtonLayout(QQuickItem *parent = nullptr);

    qreal rowSpacing() const { return m_rowSpacing; }
    void setRowSpacing(qreal spacing);
    qreal columnSpacing() const { return m_columnSpacing; }
    void setColumnSpacing(qreal spacing);
    qreal preferredWidth() const { return m_preferredWidth; }
    void setPreferredWidth(qreal width);

    static ButtonLayoutAttached *qmlAttachedProperties(QObject *object);

Q_SIGNALS:
    void rowSpacingChanged();
    void columnSpacingChanged();
    void preferredWidthChanged();

protected:
    void componentComplete() override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private Q_SLOTS:
    void updateButtons();
    void layout();
    void alignContents();

private:
    void watchParent();
    qreal placeRow(const QList<QQuickItem *> &row, qreal width, qreal y);

    QList<QQuickItem *> m_buttons;
    QPointer<QQuickItem> m_watchedParent;
    qreal m_rowSpacing;
    qreal m_columnSpacing;
    qreal m_preferredWidth;
    bool m_layouting = false;
};

class ButtonLayoutAttached : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool newLine READ newLine WRITE setNewLine NOTIFY newLineChanged)

public:
    explicit ButtonLayoutAttached(QObject *parent = nullptr) : QObject(parent) {}

    bool newLine() const { return m_newLine; }
    void setNewLine(bool newLine);

Q_SIGNALS:
    void newLineChanged();

private:
    bool m_newLine = false;
};

QML_DECLARE_TYPEINFO(ButtonLayout, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_BUTTONLAYOUT_H
