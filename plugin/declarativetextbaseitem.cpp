// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativetextbaseitem.h"
#include "inputmethodextensions.h"

DeclarativeTextBaseItem::DeclarativeTextBaseItem(QQuickItem *parent)
    : Silica::Control(parent)
{
    setFlag(ItemIsFocusScope);
}

void DeclarativeTextBaseItem::setHorizontalAlignment(HAlignment alignment)
{
    const bool wasExplicit = m_explicitHorizontalAlignment;
    m_explicitHorizontalAlignment = true;
    if (m_horizontalAlignment != alignment) {
        m_horizontalAlignment = alignment;
        emit horizontalAlignmentChanged();
    }
    if (!wasExplicit)
        emit explicitHorizontalAlignmentChanged();
}

// Follows the direction of the text, unless the alignment was set.
void DeclarativeTextBaseItem::setImplicitHorizontalAlignment(HAlignment alignment)
{
    if (!m_explicitHorizontalAlignment && m_horizontalAlignment != alignment) {
        m_horizontalAlignment = alignment;
        emit horizontalAlignmentChanged();
    }
}

void DeclarativeTextBaseItem::resetHorizontalAlignment()
{
    if (m_explicitHorizontalAlignment) {
        m_explicitHorizontalAlignment = false;
        emit explicitHorizontalAlignmentChanged();
    }
}

void DeclarativeTextBaseItem::setEditor(QQuickItem *editor)
{
    if (m_editor != editor) {
        m_editor = editor;
        emit editorChanged();
    }
}

void DeclarativeTextBaseItem::setKeyboardPalette(const QString &palette)
{
    if (m_keyboardPalette != palette) {
        m_keyboardPalette = palette;
        emit keyboardPaletteChanged();
        polish();
    }
}

void DeclarativeTextBaseItem::updatePolish()
{
    Silica::Control::updatePolish();
    if (m_editor)
        InputMethodExtensions::set(m_editor, QStringLiteral("palette"), m_keyboardPalette);
}
