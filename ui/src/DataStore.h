#pragma once

#include "Core.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

/// Typed access to the Rust core.  The core owns file access, derived data
/// and preferences; this class only converts JSON strings to Qt values and
/// keeps the small, frequently used documents parsed.
class DataStore {
public:
    explicit DataStore(Core &core);

    bool ready() const;
    QString dataDir() const;
    QString version() const;
    static QString findDataDir();

    QJsonArray quranMeta();
    QJsonObject sura(int number);
    QJsonObject hadithMeta();
    QJsonObject collection(const QString &id);
    QJsonObject namazI18n();
    QJsonObject namazPrayer(const QString &key);
    QJsonArray resolvePrayer(const QString &key);

    QJsonObject prefs();
    QString pref(const QString &key, const QString &fallback = {}) const;
    bool boolPref(const QString &key, bool fallback) const;
    int intPref(const QString &key, int fallback) const;
    void setPref(const QString &key, const QString &value);
    void setPref(const QString &key, bool value);
    void setPref(const QString &key, int value);

private:
    QJsonObject parseObject(const QString &json) const;
    QJsonArray parseArray(const QString &json) const;

    Core &m_core;
    QJsonArray m_quranMeta;
    bool m_quranMetaLoaded = false;
    QJsonObject m_hadithMeta;
    bool m_hadithMetaLoaded = false;
    QJsonObject m_namazI18n;
    bool m_namazI18nLoaded = false;
    QJsonObject m_prefs;
    bool m_prefsLoaded = false;
};
