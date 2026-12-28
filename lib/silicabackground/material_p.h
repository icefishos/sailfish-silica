// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_BACKGROUND_MATERIAL_P_H
#define SAILFISH_SILICA_BACKGROUND_MATERIAL_P_H

#include <silicaglobal.h>

#include <QExplicitlySharedDataPointer>
#include <QObject>
#include <QSizeF>

QT_BEGIN_NAMESPACE
class QSGNode;
QT_END_NAMESPACE

namespace Sailfish { namespace Silica { namespace Background {

class Background;
class BackgroundState;

class SAILFISH_SILICA_EXPORT Material : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString vertexShader READ vertexShader WRITE setVertexShader RESET resetVertexShader NOTIFY vertexShaderChanged)
    Q_PROPERTY(QString fragmentShader READ fragmentShader WRITE setFragmentShader RESET resetFragmentShader NOTIFY fragmentShaderChanged)
    Q_PROPERTY(QSizeF patternSize READ patternSize WRITE setPatternSize RESET resetPatternSize NOTIFY patternSizeChanged)
    Q_PROPERTY(bool blending READ blending WRITE setBlending NOTIFY blendingChanged)
    Q_PROPERTY(bool visible READ isVisible NOTIFY visibleChanged)
public:
    explicit Material(QObject *parent = nullptr);
    ~Material() override;

    QString vertexShader() const { return m_vertexShader; }
    void setVertexShader(const QString &shader);
    void resetVertexShader();

    QString fragmentShader() const { return m_fragmentShader; }
    void setFragmentShader(const QString &shader);
    void resetFragmentShader();

    QSizeF patternSize() const { return m_patternSize; }
    void setPatternSize(const QSizeF &size);
    void resetPatternSize();

    bool blending() const { return m_blending; }
    void setBlending(bool blending);

    // True while a visible background uses the material.
    bool isVisible() const { return m_visibleCount > 0; }
    void addVisible();
    void releaseVisible();

    QSGNode *updatePaintNode(QSGNode *oldNode, Background *background);

Q_SIGNALS:
    void vertexShaderChanged();
    void fragmentShaderChanged();
    void propertyBindingsChanged();
    void patternSizeChanged();
    void meshResolutionChanged();
    void blendingChanged();
    void visibleChanged();
    void materialChanged();

private Q_SLOTS:
    void updateAttributes();

private:
    void markShaderChanged();

    QExplicitlySharedDataPointer<BackgroundState> m_state;
    QString m_vertexShader;
    QString m_fragmentShader;
    QSizeF m_patternSize;
    uint m_serial = 0;
    int m_visibleCount = 0;
    bool m_shaderChanged = true;
    bool m_attributesChanged = true;
    bool m_blending = false;
};

}}}

#endif
