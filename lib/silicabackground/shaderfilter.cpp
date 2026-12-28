// SPDX-License-Identifier: LGPL-2.1-only

#include "shaderfilter.h"
#include "abstractfilter_p.h"

#include <QMetaProperty>
#include <QtQml>

namespace Sailfish { namespace Silica { namespace Background {

class ShaderFilterPrivate : public AbstractFilterPrivate {
public:
    void compile(FilterProgram *program) const override
    {
        FilterProgram::Shader &shader = program->addShader(vertex, fragment);

        // Properties which QML added to the filter set its uniforms.
        const QMetaObject * const metaObject = q_ptr->metaObject();
        const QMetaObject &base = ShaderFilter::staticMetaObject;
        const QMetaMethod changed = base.method(base.indexOfSlot("attributesChanged()"));
        for (Uniform &uniform : shader.uniforms) {
            const int index = metaObject->indexOfProperty(uniform.name);
            if (index < base.propertyCount()) {
                continue;
            }
            uniform.fromMaterial = true;
            uniform.propertyIndex = index;
            uniform.read(q_ptr, metaObject, qmlEngine(q_ptr), nullptr);
            const QMetaProperty property = metaObject->property(index);
            if (property.hasNotifySignal()) {
                QObject::connect(q_ptr, property.notifySignal(), q_ptr, changed, Qt::UniqueConnection);
            }
        }
    }

    QString vertex;
    QString fragment;
};

ShaderFilter::ShaderFilter(QObject *parent)
    : AbstractFilter(*new ShaderFilterPrivate, parent)
{
}

ShaderFilter::~ShaderFilter() = default;

QString ShaderFilter::vertexShader() const
{
    Q_D(const ShaderFilter);
    return d->vertex;
}

void ShaderFilter::setVertexShader(const QString &shader)
{
    Q_D(ShaderFilter);
    if (d->vertex == shader)
        return;
    d->vertex = shader;
    Q_EMIT vertexShaderChanged();
    Q_EMIT filterChanged();
}

void ShaderFilter::resetVertexShader()
{
    setVertexShader(QString());
}

QString ShaderFilter::fragmentShader() const
{
    Q_D(const ShaderFilter);
    return d->fragment;
}

void ShaderFilter::setFragmentShader(const QString &shader)
{
    Q_D(ShaderFilter);
    if (d->fragment == shader)
        return;
    d->fragment = shader;
    Q_EMIT fragmentShaderChanged();
    Q_EMIT filterChanged();
}

void ShaderFilter::resetFragmentShader()
{
    setFragmentShader(QString());
}

void ShaderFilter::attributesChanged()
{
    Q_EMIT filterChanged();
}

}}}


