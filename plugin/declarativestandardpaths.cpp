// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativestandardpaths.h"
#include "logging.h"

#include <QFile>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

static QString firstLocation(QStandardPaths::StandardLocation location)
{
    return QStandardPaths::standardLocations(location).value(0);
}

DeclarativeStandardPaths::DeclarativeStandardPaths(QObject *parent)
    : QObject(parent)
    , m_cache(firstLocation(QStandardPaths::CacheLocation))
    , m_data(firstLocation(QStandardPaths::AppDataLocation))
    , m_documents(firstLocation(QStandardPaths::DocumentsLocation))
    , m_download(firstLocation(QStandardPaths::DownloadLocation))
    , m_genericData(firstLocation(QStandardPaths::GenericDataLocation))
    , m_music(firstLocation(QStandardPaths::MusicLocation))
    , m_pictures(firstLocation(QStandardPaths::PicturesLocation))
    , m_videos(firstLocation(QStandardPaths::MoviesLocation))
    , m_home(firstLocation(QStandardPaths::HomeLocation))
    , m_temporary(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
    , m_qmlImportPath(QLibraryInfo::location(QLibraryInfo::Qml2ImportsPath) + QLatin1Char('/'))
{
}

QString DeclarativeStandardPaths::cache() const { return m_cache; }
QString DeclarativeStandardPaths::data() const { return m_data; }
QString DeclarativeStandardPaths::documents() const { return m_documents; }
QString DeclarativeStandardPaths::download() const { return m_download; }
QString DeclarativeStandardPaths::genericData() const { return m_genericData; }
QString DeclarativeStandardPaths::music() const { return m_music; }
QString DeclarativeStandardPaths::pictures() const { return m_pictures; }
QString DeclarativeStandardPaths::videos() const { return m_videos; }
QString DeclarativeStandardPaths::home() const { return m_home; }
QString DeclarativeStandardPaths::temporary() const { return m_temporary; }
QString DeclarativeStandardPaths::qmlImportPath() const { return m_qmlImportPath; }

// "Module.Name.Page" to the file of that page.
QString DeclarativeStandardPaths::resolveImport(const QString &page)
{
    const int dot = page.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) {
        const QString module = page.left(dot);
        const QString path = m_qmlImportPath + QString(module).replace(QLatin1Char('.'), QLatin1Char('/'));
        if (!m_importedModules.contains(module)) {
            m_importedModules.insert(module);
            importModule(module, path);
        }
        return path + QLatin1Char('/') + page.mid(dot + 1) + QLatin1String(".qml");
    }
    return m_qmlImportPath + page + QLatin1String(".qml");
}

// A page loaded by file name imports its own directory, not the module: that alone would not
// load the module's plugins.
void DeclarativeStandardPaths::importModule(const QString &module, const QString &path)
{
    QFile qmldir(path + QLatin1String("/qmldir"));
    if (!qmldir.open(QIODevice::ReadOnly))
        return;

    static const QRegularExpression version(QStringLiteral("(\\d+)\\.(\\d+)"));
    int major = 0;
    int minor = 0;
    QTextStream stream(&qmldir);
    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        if (line.startsWith(QLatin1Char('#')))
            continue;
        const QRegularExpressionMatch match = version.match(line);
        if (match.hasMatch()) {
            const QPair<int, int> found(match.captured(1).toInt(), match.captured(2).toInt());
            if (found > qMakePair(major, minor)) {
                major = found.first;
                minor = found.second;
            }
        }
    }
    if (major == 0 && minor == 0)
        return;

    QQmlEngine *engine = qmlEngine(this);
    if (!engine) {
        if (!m_engine)
            m_engine = new QQmlEngine(this);
        engine = m_engine;
    }
    QQmlComponent component(engine);
    component.setData(QStringLiteral("import QtQml 2.0; import %1 %2.%3; QtObject {}")
                          .arg(module).arg(major).arg(minor).toUtf8(), QUrl());
    delete component.create();
    if (component.isError()) {
        qCWarning(lcSilicaCoreLog) << "Cannot import" << module << major << minor << "for" << path
                                   << component.errors();
    }
}
