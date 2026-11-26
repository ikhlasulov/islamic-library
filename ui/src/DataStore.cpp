#include "DataStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcessEnvironment>

DataStore::DataStore(Core &core) : m_core(core) {
    m_prefs = parseObject(takeCoreString(library_core_prefs_json(m_core.handle())));
    m_prefsLoaded = true;
}

QString DataStore::findDataDir() {
    const QString fromEnv =
        QProcessEnvironment::systemEnvironment().value(QStringLiteral("ISLAMIC_LIBRARY_DATA_DIR"));
    if (!fromEnv.isEmpty()) {
        return QDir(fromEnv).absolutePath();
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        appDir + QStringLiteral("/../share/islamic-library/data"),
        appDir + QStringLiteral("/data"),
        appDir + QStringLiteral("/../../assets/data"),
#ifdef ISLAMIC_LIBRARY_SOURCE_DIR
        QStringLiteral(ISLAMIC_LIBRARY_SOURCE_DIR) + QStringLiteral("/assets/data"),
#endif
        QStringLiteral("/usr/share/islamic-library/data"),
        QStringLiteral("/usr/local/share/islamic-library/data"),
        QStringLiteral("/app/share/islamic-library/data"),
    };
    for (const QString &candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.isDir() && QFileInfo(candidate + QStringLiteral("/quran/meta.json")).isFile()) {
            return info.absoluteFilePath();
        }
    }
    return {};
}

bool DataStore::ready() const {
    return library_core_is_ready(m_core.handle()) != 0;
}

QString DataStore::dataDir() const {
    return takeCoreString(library_core_data_dir(m_core.handle()));
}

QString DataStore::version() const {
    return takeCoreString(library_core_version());
}

QJsonObject DataStore::parseObject(const QString &json) const {
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    return document.object();
}

QJsonArray DataStore::parseArray(const QString &json) const {
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    return document.array();
}

QJsonArray DataStore::quranMeta() {
    if (!m_quranMetaLoaded) {
        m_quranMeta = parseArray(takeCoreString(library_core_quran_meta_json(m_core.handle())));
        m_quranMetaLoaded = true;
    }
    return m_quranMeta;
}

QJsonObject DataStore::sura(int number) {
    return parseObject(takeCoreString(library_core_sura_json(m_core.handle(), number)));
}

QJsonObject DataStore::hadithMeta() {
    if (!m_hadithMetaLoaded) {
        m_hadithMeta = parseObject(takeCoreString(library_core_hadith_meta_json(m_core.handle())));
        m_hadithMetaLoaded = true;
    }
    return m_hadithMeta;
}

QJsonObject DataStore::collection(const QString &id) {
    return parseObject(takeCoreString(
        library_core_hadith_collection_json(m_core.handle(), id.toUtf8().constData())));
}

QJsonObject DataStore::namazI18n() {
    if (!m_namazI18nLoaded) {
        m_namazI18n = parseObject(takeCoreString(library_core_namaz_i18n_json(m_core.handle())));
        m_namazI18nLoaded = true;
    }
    return m_namazI18n;
}

QJsonObject DataStore::namazPrayer(const QString &key) {
    return parseObject(takeCoreString(
        library_core_namaz_prayer_json(m_core.handle(), key.toUtf8().constData())));
}

QJsonArray DataStore::resolvePrayer(const QString &key) {
    return parseArray(takeCoreString(
        library_core_resolve_prayer_json(m_core.handle(), key.toUtf8().constData())));
}

QJsonObject DataStore::prefs() {
    if (!m_prefsLoaded) {
        m_prefs = parseObject(takeCoreString(library_core_prefs_json(m_core.handle())));
        m_prefsLoaded = true;
    }
    return m_prefs;
}

QString DataStore::pref(const QString &key, const QString &fallback) const {
    const auto value = m_prefs.value(key);
    return value.isString() ? value.toString() : fallback;
}

bool DataStore::boolPref(const QString &key, bool fallback) const {
    const QString value = pref(key);
    if (value.isEmpty()) {
        return fallback;
    }
    return value == QLatin1String("1") || value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

int DataStore::intPref(const QString &key, int fallback) const {
    bool ok = false;
    const int value = pref(key).toInt(&ok);
    return ok ? value : fallback;
}

void DataStore::setPref(const QString &key, const QString &value) {
    const QByteArray keyUtf8 = key.toUtf8();
    const QByteArray valueUtf8 = value.toUtf8();
    library_core_set_pref(m_core.handle(), keyUtf8.constData(), valueUtf8.constData());
    m_prefs.insert(key, value);
}

void DataStore::setPref(const QString &key, bool value) {
    setPref(key, QString(value ? QStringLiteral("1") : QStringLiteral("0")));
}

void DataStore::setPref(const QString &key, int value) {
    setPref(key, QString::number(value));
}
