// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_AUTOFILL_H
#define SAILFISH_SILICA_PLUGIN_AUTOFILL_H

#include <QBasicTimer>
#include <QMetaProperty>
#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QQuickItem>
#include <QSharedPointer>
#include <QStringList>
#include <qqml.h>

class AutoFillDatabase;

// Remembers what was entered in a text field and suggests it again.
class AutoFill : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QString key READ key WRITE setKey NOTIFY keyChanged)
    Q_PROPERTY(QString partialText READ partialText WRITE setPartialText NOTIFY partialTextChanged)
    Q_PROPERTY(int maximumSuggestions READ maximumSuggestions WRITE setMaximumSuggestions NOTIFY maximumSuggestionsChanged)
    Q_PROPERTY(bool canRemove READ canRemove WRITE setCanRemove NOTIFY canRemoveChanged)
    Q_PROPERTY(QStringList suggestions READ suggestions WRITE setSuggestions NOTIFY suggestionsChanged)
    Q_PROPERTY(QQuickItem* inputItem READ inputItem WRITE setInputItem NOTIFY inputItemChanged)
public:
    explicit AutoFill(QObject *parent = nullptr);
    ~AutoFill() override;

    QString key() const;
    void setKey(const QString &k);

    QString partialText() const;
    void setPartialText(const QString &t);

    int maximumSuggestions() const;
    void setMaximumSuggestions(int v);

    bool canRemove() const;
    void setCanRemove(bool v);

    QStringList suggestions() const;
    void setSuggestions(const QStringList &s);

    QQuickItem *inputItem() const;
    void setInputItem(QQuickItem *i);

    Q_INVOKABLE void insert(const QString &suggestion);
    Q_INVOKABLE void remove(const QString &suggestion);
    Q_INVOKABLE void save();

    void classBegin() override;
    void componentComplete() override;

    bool eventFilter(QObject *object, QEvent *event) override;

    static AutoFill *qmlAttachedProperties(QObject *object);

Q_SIGNALS:
    void keyChanged();
    void partialTextChanged();
    void maximumSuggestionsChanged();
    void canRemoveChanged();
    void suggestionsChanged();
    void inputItemChanged();
    void suggestionRemoved(const QString &suggestion);

protected:
    void timerEvent(QTimerEvent *event) override;

private Q_SLOTS:
    void sourceTextChanged();

private:
    void findSource();
    void findInputItem();
    void changeInputItem(QQuickItem *item);
    void changePartialText(const QString &text);
    void changeSuggestions(const QStringList &suggestions);
    void removeSuggestion(const QString &suggestion);
    void updateSuggestions();
    void scheduleUpdate(int delay = 200);
    void updateInputMethod();

    QSharedPointer<AutoFillDatabase> m_database;
    QString m_key;
    QString m_partialText;
    QString m_savedText;
    QStringList m_suggestions;
    QPointer<QQuickItem> m_inputItem;
    QPointer<QQuickItem> m_source;
    QMetaProperty m_textProperty;
    QBasicTimer m_updateTimer;
    int m_maximumSuggestions = 10;
    bool m_complete = true;
    bool m_canRemove = true;
    bool m_loaded = false;
    // Set once the property was given from outside
    bool m_ownPartialText = false;
    bool m_ownSuggestions = false;
    bool m_ownInputItem = false;
};

QML_DECLARE_TYPEINFO(AutoFill, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_AUTOFILL_H
