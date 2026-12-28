// SPDX-License-Identifier: LGPL-2.1-only

#include "buttonlayout.h"

#include <QSet>
#include <QVector>
#include <private/qquickitem_p.h>

#include "silicatheme.h"

namespace {

// Buttons come in the widths of the theme, only longer ones have their own.
qreal buttonWidth(const QQuickItem *button)
{
    const Silica::Theme *theme = Silica::Theme::instance();
    const qreal width = button->implicitWidth();
    for (qreal step : { theme->buttonWidthExtraSmall(), theme->buttonWidthSmall(),
                        theme->buttonWidthMedium(), theme->buttonWidthLarge() }) {
        if (width <= step)
            return step;
    }
    return width;
}

bool startsLine(QQuickItem *button)
{
    auto *attached = qobject_cast<ButtonLayoutAttached *>(
                qmlAttachedPropertiesObject<ButtonLayout>(button, false));
    return attached && attached->newLine();
}

} // namespace

void ButtonLayoutAttached::setNewLine(bool newLine)
{
    if (m_newLine != newLine) {
        m_newLine = newLine;
        emit newLineChanged();
    }
}

ButtonLayout::ButtonLayout(QQuickItem *parent)
    : QQuickItem(parent)
    , m_rowSpacing(Silica::Theme::instance()->paddingLarge())
    , m_columnSpacing(Silica::Theme::instance()->paddingLarge())
    , m_preferredWidth(Silica::Theme::instance()->buttonWidthSmall())
{
}

ButtonLayoutAttached *ButtonLayout::qmlAttachedProperties(QObject *object)
{
    return new ButtonLayoutAttached(object);
}

void ButtonLayout::setRowSpacing(qreal spacing)
{
    if (m_rowSpacing != spacing) {
        m_rowSpacing = spacing;
        layout();
        emit rowSpacingChanged();
    }
}

void ButtonLayout::setColumnSpacing(qreal spacing)
{
    if (m_columnSpacing != spacing) {
        m_columnSpacing = spacing;
        layout();
        emit columnSpacingChanged();
    }
}

void ButtonLayout::setPreferredWidth(qreal width)
{
    if (m_preferredWidth != width) {
        m_preferredWidth = width;
        layout();
        emit preferredWidthChanged();
    }
}

void ButtonLayout::componentComplete()
{
    QQuickItem::componentComplete();
    watchParent();
    updateButtons();
}

void ButtonLayout::itemChange(ItemChange change, const ItemChangeData &data)
{
    QQuickItem::itemChange(change, data);
    if (change == ItemChildRemovedChange) {
        disconnect(data.item, nullptr, this, nullptr);
        if (auto *attached = qmlAttachedPropertiesObject<ButtonLayout>(data.item, false))
            disconnect(attached, nullptr, this, nullptr);
    }
    if (change == ItemChildAddedChange || change == ItemChildRemovedChange) {
        if (isComponentComplete())
            updateButtons();
    } else if (change == ItemParentHasChanged) {
        watchParent();
    }
}

void ButtonLayout::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChanged(newGeometry, oldGeometry);
    if (newGeometry.width() != oldGeometry.width())
        layout();
}

// As wide as the parent, unless a width is set.
void ButtonLayout::watchParent()
{
    if (m_watchedParent)
        disconnect(m_watchedParent, nullptr, this, nullptr);
    m_watchedParent = parentItem();
    if (m_watchedParent) {
        const auto update = [this] { setImplicitWidth(m_watchedParent->width()); };
        connect(m_watchedParent, &QQuickItem::widthChanged, this, update);
        update();
    }
}

void ButtonLayout::updateButtons()
{
    m_buttons.clear();
    const auto children = childItems();
    for (QQuickItem *child : children) {
        connect(child, &QQuickItem::visibleChanged, this, &ButtonLayout::updateButtons, Qt::UniqueConnection);
        connect(child, &QQuickItem::implicitWidthChanged, this, &ButtonLayout::layout, Qt::UniqueConnection);
        if (auto *attached = qobject_cast<ButtonLayoutAttached *>(
                    qmlAttachedPropertiesObject<ButtonLayout>(child, false))) {
            connect(attached, &ButtonLayoutAttached::newLineChanged,
                    this, &ButtonLayout::layout, Qt::UniqueConnection);
        }
        // Other items, a Repeater for one, are left alone.
        if (QQuickItemPrivate::get(child)->explicitVisible
                && child->property("__silica_button").isValid()) {
            m_buttons.append(child);
        }
    }
    layout();
}

qreal ButtonLayout::placeRow(const QList<QQuickItem *> &row, qreal width, qreal y)
{
    const qreal left = (this->width() - row.count() * width - (row.count() - 1) * m_columnSpacing) / 2;
    qreal height = 0;
    for (int i = 0; i < row.count(); ++i) {
        row.at(i)->setPosition(QPointF(qRound(left + i * (width + m_columnSpacing)), y));
        row.at(i)->setWidth(width);
        height = qMax(height, row.at(i)->height());
    }
    return y + height + m_rowSpacing;
}

void ButtonLayout::layout()
{
    if (m_layouting || !isComponentComplete() || m_buttons.isEmpty())
        return;
    m_layouting = true;

    const Silica::Theme *theme = Silica::Theme::instance();
    const qreal available = width() - 2 * theme->horizontalPageMargin();
    const bool narrow = m_preferredWidth == theme->buttonWidthExtraSmall();
    for (QQuickItem *button : qAsConst(m_buttons)) {
        if (button->property("_implicitPreferredWidth").isValid())
            button->setProperty("_implicitPreferredWidth", m_preferredWidth);
    }

    const auto fits = [&](int count, qreal width) {
        return count * width + (count - 1) * m_columnSpacing <= available;
    };

    // The number of columns is one that fits everywhere and leaves no odd row.
    const int count = m_buttons.count();
    int columns = count;
    int inRow = 1;
    qreal rowWidth = 0;
    for (int i = 1; i < count; ++i) {
        const qreal width = buttonWidth(m_buttons.at(i));
        rowWidth = qMax(rowWidth, width);
        if (!fits(inRow + 1, rowWidth) || startsLine(m_buttons.at(i))) {
            columns = qMin(columns, inRow);
            inRow = 1;
            rowWidth = qMax(m_preferredWidth, width);
        } else {
            ++inRow;
        }
    }
    while (count % columns != 0)
        --columns;

    struct Row {
        QList<QQuickItem *> buttons;
        qreal width;
    };
    QVector<Row> rows;
    for (QQuickItem *button : qAsConst(m_buttons)) {
        const qreal width = qMax(m_preferredWidth, buttonWidth(button));
        if (!rows.isEmpty()) {
            Row &row = rows.last();
            const qreal common = qMax(row.width, width);
            if (row.buttons.count() < columns && !startsLine(button)
                    && fits(row.buttons.count() + 1, common)) {
                row.buttons.append(button);
                row.width = common;
                continue;
            }
        }
        rows.append({ { button }, width });
    }

    qreal y = 0;
    if (narrow && count == 3 && rows.count() > 1
            && qMax(m_buttons.at(0)->width(), m_buttons.at(2)->width()) <= theme->buttonWidthSmall()) {
        // Three small ones: the middle one goes on top of the other two.
        const qreal width = theme->buttonWidthSmall();
        y = placeRow({ m_buttons.at(1) }, qMax(width, m_buttons.at(1)->width()), y);
        y = placeRow({ m_buttons.at(0), m_buttons.at(2) }, width, y);
    } else {
        // Rows after each other with as many buttons get the same width.
        for (int first = 0; first < rows.count();) {
            int end = first;
            qreal width = 0;
            while (end < rows.count() && rows.at(end).buttons.count() == rows.at(first).buttons.count())
                width = qMax(width, rows.at(end++).width);
            for (; first < end; ++first)
                y = placeRow(rows.at(first).buttons, width, y);
        }
    }
    setImplicitHeight(y - m_rowSpacing);

    m_layouting = false;
    alignContents();
}

// The icons of buttons above each other start at the same place.
void ButtonLayout::alignContents()
{
    QSet<int> lines;
    QList<QQuickItem *> withIcon;
    qreal contentWidth = 0;
    for (QQuickItem *button : qAsConst(m_buttons)) {
        auto *image = button->findChild<QQuickItem *>(QStringLiteral("image"));
        auto *label = button->findChild<QQuickItem *>(QStringLiteral("label"));
        auto *content = button->findChild<QQuickItem *>(QStringLiteral("contentRow"));
        const QVariant direction = button->property("layoutDirection");
        if (!image || !label || !content || !direction.isValid())
            continue;
        lines.insert(int(button->y()));
        if (direction.toInt() == Qt::LeftToRight && !image->property("source").toString().isEmpty()
                && !label->property("text").toString().isEmpty()) {
            contentWidth = qMax(contentWidth, content->width());
            withIcon.append(button);
        }
    }
    if (withIcon.count() < 2)
        return;

    const bool align = lines.count() == m_buttons.count();
    for (QQuickItem *button : qAsConst(withIcon)) {
        auto *content = button->findChild<QQuickItem *>(QStringLiteral("contentRow"));
        content->setProperty("alignLeft", align);
        if (align) {
            content->setX(int(button->width() - contentWidth) / 2);
            connect(content, &QQuickItem::widthChanged,
                    this, &ButtonLayout::alignContents, Qt::UniqueConnection);
        } else {
            disconnect(content, &QQuickItem::widthChanged, this, &ButtonLayout::alignContents);
        }
    }
}
