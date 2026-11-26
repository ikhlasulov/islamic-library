#pragma once

#include <QJsonObject>
#include <QString>

// C ABI implemented in crates/core/src/lib.rs.
extern "C" {
void *library_core_new(void);
void library_core_free(void *core);
void library_core_free_string(char *value);
char *library_core_version(void);

int library_core_set_data_dir(void *core, const char *dir);
int library_core_is_ready(void *core);
char *library_core_data_dir(void *core);

char *library_core_quran_meta_json(void *core);
char *library_core_sura_json(void *core, int number);
char *library_core_hadith_meta_json(void *core);
char *library_core_hadith_collection_json(void *core, const char *id);

char *library_core_namaz_steps_json(void *core);
char *library_core_namaz_quotes_json(void *core);
char *library_core_namaz_surahs_json(void *core);
char *library_core_namaz_i18n_json(void *core);
char *library_core_namaz_prayer_json(void *core, const char *key);
char *library_core_resolve_prayer_json(void *core, const char *key);

char *library_core_prefs_json(void *core);
int library_core_set_pref(void *core, const char *key, const char *value);
int library_core_remove_pref(void *core, const char *key);
}

class Core {
public:
    Core();
    ~Core();
    Core(const Core &) = delete;
    Core &operator=(const Core &) = delete;

    void *handle() const { return m_handle; }

private:
    void *m_handle = nullptr;
};

QString takeCoreString(char *value);
