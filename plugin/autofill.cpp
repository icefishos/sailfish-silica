// SPDX-License-Identifier: LGPL-2.1-only

#include "autofill.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QKeyEvent>
#include <QQmlInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QWeakPointer>

#include "inputmethodextensions.h"
#include "logging.h"

namespace {

const int MaximumStored = 50;

QQuickItem *findTextInput(QQuickItem *item)
{
    if (item->flags() & QQuickItem::ItemAcceptsInputMethod)
        return item;
    const auto children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *input = findTextInput(child))
            return input;
    }
    return nullptr;
}

} // namespace

// One text file per key, with one suggestion per line and the last used one first.
class AutoFillDatabase
{
public:
    static QSharedPointer<AutoFillDatabase> instance()
    {
        static QWeakPointer<AutoFillDatabase> shared;
        QSharedPointer<AutoFillDatabase> database = shared.toStrongRef();
        if (!database) {
            database.reset(new AutoFillDatabase);
            shared = database;
        }
        return database;
    }

    ~AutoFillDatabase()
    {
        save();
    }

    void save()
    {
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
            save(it.key(), &it.value());
    }

    // Everything that uses the database
    QList<AutoFill *> users;

    QStringList find(const QString &key, const QString &text, int maximum)
    {
        const QStringList &all = entry(key).suggestions;
        if (text.isEmpty())
            return all.mid(0, maximum);

        QStringList found;
        for (const QString &suggestion : all) {
            if (found.count() >= maximum)
                break;
            if (suggestion != text && suggestion.contains(text, Qt::CaseInsensitive))
                found.append(suggestion);
        }
        return found;
    }

    void insert(const QString &key, const QString &text)
    {
        Entry &stored = entry(key);
        if (!stored.suggestions.isEmpty() && stored.suggestions.first() == text)
            return;
        stored.suggestions.removeOne(text);
        stored.suggestions.prepend(text);
        while (stored.suggestions.count() > MaximumStored)
            stored.suggestions.removeLast();
        stored.changed = true;
    }

    void remove(const QString &key, const QString &text)
    {
        Entry &stored = entry(key);
        if (stored.suggestions.removeOne(text))
            stored.changed = true;
    }

private:
    struct Entry {
        QStringList suggestions;
        bool loaded = false;
        bool changed = false;
    };

    AutoFillDatabase()
        : m_directory(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                      + QLatin1String("/autofill"))
    {
        if (!m_directory.mkpath(QStringLiteral(".")))
            qCWarning(lcSilicaCoreLog) << "Cannot create the directory for auto fill suggestions";
    }

    Entry &entry(const QString &key)
    {
        Entry &stored = m_entries[key];
        if (!stored.loaded) {
            stored.loaded = true;
            QFile file(m_directory.absoluteFilePath(key));
            if (file.open(QIODevice::ReadOnly)) {
                while (!file.atEnd()) {
                    const QString line = QString::fromUtf8(file.readLine().trimmed());
                    if (!line.isEmpty())
                        stored.suggestions.append(line);
                }
            }
        }
        return stored;
    }

    void save(const QString &key, Entry *stored)
    {
        if (!stored->changed)
            return;
        stored->changed = false;
        QSaveFile file(m_directory.absoluteFilePath(key));
        if (!file.open(QIODevice::WriteOnly))
            return;
        for (const QString &suggestion : qAsConst(stored->suggestions))
            file.write(suggestion.toUtf8() + '\n');
        file.commit();
    }

    QDir m_directory;
    QHash<QString, Entry> m_entries;
};

AutoFill::AutoFill(QObject *parent)
    : QObject(parent)
    , m_database(AutoFillDatabase::instance())
{
    m_database->users.append(this);
    findSource();
    sourceTextChanged();
}

AutoFill::~AutoFill()
{
    m_database->users.removeOne(this);
}

AutoFill *AutoFill::qmlAttachedProperties(QObject *object)
{
    return new AutoFill(object);
}

void AutoFill::classBegin()
{
    m_complete = false;
}

void AutoFill::componentComplete()
{
    findSource();
    if (!m_ownPartialText)
        sourceTextChanged();
    if (!m_ownInputItem)
        findInputItem();
    m_complete = true;
    m_savedText = m_partialText;
    if (!m_key.isEmpty() && !m_ownSuggestions)
        updateSuggestions();
}

QString AutoFill::key() const
{
    return m_key;
}

void AutoFill::setKey(const QString &k)
{
    // It becomes a file name
    static const QRegularExpression unwanted(QStringLiteral("[^\\w\\.]"));
    QString key = k;
    key.remove(unwanted);
    if (m_key == key)
        return;

    m_key = key;
    Q_EMIT keyChanged();
    m_updateTimer.stop();
    if (!m_key.isEmpty())
        scheduleUpdate(0);
}

QString AutoFill::partialText() const
{
    return m_partialText;
}

void AutoFill::setPartialText(const QString &t)
{
    m_ownPartialText = true;
    changePartialText(t);
}

void AutoFill::changePartialText(const QString &text)
{
    const QString simplified = text.simplified();
    if (m_partialText == simplified)
        return;
    m_partialText = simplified;
    Q_EMIT partialTextChanged();
    scheduleUpdate();
}

int AutoFill::maximumSuggestions() const
{
    return m_maximumSuggestions;
}

void AutoFill::setMaximumSuggestions(int v)
{
    const int maximum = qMax(0, v);
    if (m_maximumSuggestions == maximum)
        return;

    const bool wasFull = m_suggestions.count() == m_maximumSuggestions;
    m_maximumSuggestions = maximum;
    if (!m_ownSuggestions) {
        if (m_suggestions.count() > maximum) {
            m_suggestions = m_suggestions.mid(0, maximum);
            updateInputMethod();
            Q_EMIT suggestionsChanged();
        } else if (wasFull && !m_key.isEmpty()) {
            scheduleUpdate();
        }
    }
    Q_EMIT maximumSuggestionsChanged();
}

bool AutoFill::canRemove() const
{
    return m_canRemove;
}

void AutoFill::setCanRemove(bool v)
{
    if (m_canRemove == v)
        return;
    m_canRemove = v;
    Q_EMIT canRemoveChanged();
    updateInputMethod();
}

QStringList AutoFill::suggestions() const
{
    // The stored ones are read when somebody first asks for them
    if (!m_ownSuggestions && !m_loaded)
        const_cast<AutoFill *>(this)->updateSuggestions();
    return m_suggestions;
}

void AutoFill::setSuggestions(const QStringList &s)
{
    m_ownSuggestions = true;
    changeSuggestions(s);
}

void AutoFill::changeSuggestions(const QStringList &suggestions)
{
    const bool notify = m_ownSuggestions || m_loaded;
    m_loaded = true;
    if (m_suggestions == suggestions)
        return;
    m_suggestions = suggestions;
    if (notify)
        Q_EMIT suggestionsChanged();
    updateInputMethod();
}

void AutoFill::updateSuggestions()
{
    changeSuggestions(m_database->find(m_key, m_partialText, m_maximumSuggestions));
}

void AutoFill::scheduleUpdate(int delay)
{
    if (m_complete && !m_ownSuggestions && !m_updateTimer.isActive())
        m_updateTimer.start(delay, this);
}

void AutoFill::timerEvent(QTimerEvent *event)
{
    if (event->timerId() != m_updateTimer.timerId()) {
        QObject::timerEvent(event);
        return;
    }
    m_updateTimer.stop();
    if (!m_ownSuggestions)
        updateSuggestions();
}

QQuickItem *AutoFill::inputItem() const
{
    return m_inputItem;
}

void AutoFill::setInputItem(QQuickItem *i)
{
    m_ownInputItem = true;
    changeInputItem(i);
}

void AutoFill::changeInputItem(QQuickItem *item)
{
    if (m_inputItem == item)
        return;
    if (m_inputItem)
        m_inputItem->removeEventFilter(this);
    m_inputItem = item;
    if (m_inputItem)
        m_inputItem->installEventFilter(this);
    Q_EMIT inputItemChanged();
}

// The text field is the parent, or the focus scope around it.
void AutoFill::findSource()
{
    if (m_source)
        disconnect(m_source, nullptr, this, nullptr);

    m_source = qobject_cast<QQuickItem *>(parent());
    while (m_source && !m_source->isFocusScope())
        m_source = m_source->parentItem();
    if (!m_source)
        return;

    const QMetaObject *type = m_source->metaObject();
    m_textProperty = type->property(type->indexOfProperty("text"));
    if (!m_textProperty.hasNotifySignal()) {
        m_source = nullptr;
        return;
    }
    connect(m_source, m_textProperty.notifySignal(), this,
            staticMetaObject.method(staticMetaObject.indexOfSlot("sourceTextChanged()")));
    if (!m_ownInputItem)
        findInputItem();
}

void AutoFill::findInputItem()
{
    changeInputItem(m_source ? findTextInput(m_source) : nullptr);
}

void AutoFill::sourceTextChanged()
{
    if (m_source) {
        m_ownPartialText = false;
        changePartialText(m_textProperty.read(m_source).toString());
    }
}

void AutoFill::insert(const QString &suggestion)
{
    const QString text = suggestion.simplified();
    if (m_key.isEmpty()) {
        qmlInfo(this) << "Cannot insert a suggestion without a key";
    } else if (text.isEmpty()) {
        qmlInfo(this) << "Cannot insert an empty suggestion";
    } else {
        m_savedText = text;
        m_database->insert(m_key, text);
        scheduleUpdate();
    }
}

void AutoFill::remove(const QString &suggestion)
{
    if (m_key.isEmpty())
        qmlInfo(this) << "Cannot remove a suggestion without a key";
    else
        removeSuggestion(suggestion.simplified());
}

void AutoFill::removeSuggestion(const QString &suggestion)
{
    if (!m_key.isEmpty())
        m_database->remove(m_key, suggestion);
    if (m_suggestions.removeOne(suggestion)) {
        updateInputMethod();
        Q_EMIT suggestionsChanged();
    }
}

// Stores the text of every field in the parent item, so one call serves a whole form.
void AutoFill::save()
{
    auto *form = qobject_cast<QQuickItem *>(parent());
    for (AutoFill *field : qAsConst(m_database->users)) {
        if (field->m_ownSuggestions || field->m_key.isEmpty() || field->m_partialText.isEmpty()
                || field->m_partialText == field->m_savedText) {
            continue;
        }
        auto *item = qobject_cast<QQuickItem *>(field->parent());
        if (form && item && (item == form || form->isAncestorOf(item))) {
            m_database->insert(field->m_key, field->m_partialText);
            field->m_savedText = field->m_partialText;
        }
    }
    m_database->save();
}

bool AutoFill::eventFilter(QObject *object, QEvent *event)
{
    if (!m_inputItem || object != m_inputItem)
        return QObject::eventFilter(object, event);

    if (event->type() == QEvent::KeyPress) {
        // The keyboard removes a suggestion with a delete key that carries its text.
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Delete
                && key->modifiers() == Qt::KeyboardModifiers(int(0x80000000))) {
            const QString text = key->text();
            removeSuggestion(text);
            Q_EMIT suggestionRemoved(text);
            return true;
        }
    } else if (event->type() == QEvent::FocusIn && !m_ownSuggestions && !m_loaded) {
        updateSuggestions();
    }
    return false;
}

void AutoFill::updateInputMethod()
{
    if (m_inputItem) {
        InputMethodExtensions::set(m_inputItem, {
            { QStringLiteral("autoFillSuggestions"), m_suggestions },
            { QStringLiteral("autoFillCanRemove"), m_canRemove }
        });
    }
}
