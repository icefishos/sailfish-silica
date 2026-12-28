// SPDX-License-Identifier: LGPL-2.1-only

#include "textlayoutmodel.h"
#include <QTextLayout>
#include <QTextOption>

TextLayoutModel::TextLayoutModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void TextLayoutModel::setText(const QString &text)
{
    if (m_text != text) {
        m_text = text;
        updateLayout();
        emit textChanged();
    }
}

void TextLayoutModel::setFont(const QFont &font)
{
    if (m_font != font) {
        m_font = font;
        updateLayout();
        emit fontChanged();
    }
}

void TextLayoutModel::setWidth(qreal width)
{
    if (m_width != width) {
        m_width = width;
        updateLayout();
        emit widthChanged();
    }
}

void TextLayoutModel::setWrapMode(int mode)
{
    if (m_wrapMode != mode) {
        m_wrapMode = mode;
        updateLayout();
        emit wrapModeChanged();
    }
}

void TextLayoutModel::setMaximumLineCount(int count)
{
    if (m_maximumLineCount != count) {
        m_maximumLineCount = count;
        updateLayout();
        emit maximumLineCountChanged();
    }
}

int TextLayoutModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_lines.size();
}

QVariant TextLayoutModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_lines.size()) {
        return QVariant();
    }

    const TextLineInfo &line = m_lines.at(index.row());

    switch (role) {
    case LineNumberRole:
        return line.lineNumber;
    case TextRole:
        return line.text;
    case LengthRole:
        return line.length;
    case WidthRole:
        return line.width;
    case HeightRole:
        return line.height;
    case ElidedRole:
        return line.elided;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> TextLayoutModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[LineNumberRole] = "lineNumber";
    roles[TextRole] = "text";
    roles[LengthRole] = "length";
    roles[WidthRole] = "width";
    roles[HeightRole] = "height";
    roles[ElidedRole] = "elided";
    return roles;
}

void TextLayoutModel::updateLayout()
{
    beginResetModel();
    m_lines.clear();

    if (!m_text.isEmpty() && m_width > 0) {
        QString text = m_text;
        text.replace(QLatin1Char('\n'), QChar::LineSeparator);
        QTextLayout layout(text, m_font);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapMode(m_wrapMode));
        layout.setTextOption(option);

        layout.beginLayout();
        while (m_lines.count() < m_maximumLineCount) {
            QTextLine line = layout.createLine();
            if (!line.isValid())
                break;
            // The last line takes all that is left and gets elided
            if (m_lines.count() == m_maximumLineCount - 1) {
                option.setWrapMode(QTextOption::NoWrap);
                layout.setTextOption(option);
            }
            line.setLineWidth(m_width);

            TextLineInfo info;
            info.lineNumber = m_lines.count() + 1;
            info.text = text.mid(line.textStart(), line.textLength());
            info.length = line.textLength();
            info.width = qMin(m_width, line.naturalTextWidth());
            info.height = line.height();
            info.elided = line.naturalTextWidth() > m_width;
            m_lines.append(info);
        }
        layout.endLayout();
    }

    endResetModel();
    emit lineCountChanged();
}
