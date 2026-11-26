//! Native core for the Islamic Library.
//!
//! The Rust side owns data access, derived data (merged hadith editions,
//! resolved prayer steps) and preferences.  The Qt frontend talks to it
//! through a small C ABI that exchanges JSON strings, following the same
//! pattern as Namaz.

mod prefs;
mod steps;

use prefs::Prefs;
use serde_json::{json, Value};
use std::collections::HashMap;
use std::ffi::{CStr, CString};
use std::os::raw::c_char;
use std::path::PathBuf;
use std::sync::{Mutex, MutexGuard};

struct Inner {
    data_dir: PathBuf,
    prefs: Prefs,
    cache: HashMap<String, String>,
}

impl Inner {
    fn new() -> Self {
        Self {
            data_dir: PathBuf::new(),
            prefs: Prefs::load(),
            cache: HashMap::new(),
        }
    }

    fn set_data_dir(&mut self, dir: PathBuf) -> bool {
        let ok = dir.join("quran/meta.json").is_file() && dir.join("hadith/meta.json").is_file();
        if ok {
            self.data_dir = dir;
            self.cache.clear();
        }
        ok
    }

    fn read(&mut self, relative: &str) -> Option<String> {
        if self.data_dir.as_os_str().is_empty() {
            return None;
        }
        if let Some(value) = self.cache.get(relative) {
            return Some(value.clone());
        }
        let text = std::fs::read_to_string(self.data_dir.join(relative)).ok()?;
        self.cache.insert(relative.to_string(), text.clone());
        Some(text)
    }

    fn read_json(&mut self, relative: &str) -> Option<Value> {
        serde_json::from_str(&self.read(relative)?).ok()
    }

    fn hadith_collection(&mut self, id: &str) -> Option<String> {
        let key = format!("derived/hadith/{id}");
        if let Some(value) = self.cache.get(&key) {
            return Some(value.clone());
        }

        let meta = self.read_json("hadith/meta.json")?;
        let collection = meta
            .get("collections")?
            .as_array()?
            .iter()
            .find(|item| item.get("id").and_then(Value::as_str) == Some(id))?
            .clone();
        let editions = meta.get("editions")?.as_object()?;
        let has_russian = collection
            .get("has_russian")
            .and_then(Value::as_bool)
            .unwrap_or(false);
        let rus_key = format!("rus-{id}");
        let ara_key = format!("ara-{id}");
        let use_russian = has_russian && editions.contains_key(&rus_key);
        let sections = editions
            .get(if use_russian { &rus_key } else { &ara_key })
            .and_then(|edition| edition.get("sections"))
            .cloned()
            .unwrap_or_else(|| json!([]));

        let arabic = self.read_json(&format!("hadith/editions/{ara_key}.json"))?;
        let russian = if use_russian {
            self.read_json(&format!("hadith/editions/{rus_key}.json"))
        } else {
            None
        };
        let mut russian_by_number: HashMap<i64, &Value> = HashMap::new();
        if let Some(rows) = russian.as_ref().and_then(Value::as_array) {
            for row in rows {
                if let Some(number) = number_of(row) {
                    russian_by_number.insert(number, row);
                }
            }
        }

        let mut rows = Vec::new();
        for row in arabic.as_array()? {
            let number = number_of(row).unwrap_or(0);
            let russian_row = russian_by_number.get(&number).copied();
            let reference = row.get("reference").cloned().unwrap_or(Value::Null);
            rows.push(json!({
                "n": number,
                "ar": text_of(row.get("text")),
                "ru": russian_row
                    .and_then(|value| value.get("text"))
                    .and_then(Value::as_str)
                    .unwrap_or_default(),
                "book": reference.get("book").cloned().unwrap_or(Value::Null),
                "ref": reference.get("hadith").cloned().unwrap_or(Value::Null),
            }));
        }

        let value = json!({
            "id": id,
            "nameRu": collection.get("name_ru").and_then(Value::as_str).unwrap_or(id),
            "nameAr": collection.get("name_ar").and_then(Value::as_str).unwrap_or_default(),
            "authorRu": collection.get("author_ru").and_then(Value::as_str).unwrap_or_default(),
            "hasRussian": has_russian,
            "count": collection.get("hadiths_count").cloned().unwrap_or(json!(rows.len())),
            "sections": sections,
            "rows": rows,
        });
        let encoded = serde_json::to_string(&value).ok()?;
        self.cache.insert(key, encoded.clone());
        Some(encoded)
    }

    fn resolve_prayer(&mut self, key: &str) -> Option<String> {
        let cache_key = format!("derived/prayer/{key}");
        if let Some(value) = self.cache.get(&cache_key) {
            return Some(value.clone());
        }
        if !key
            .chars()
            .all(|ch| ch.is_ascii_lowercase() || ch == '_' || ch == '-')
        {
            return None;
        }
        let prayer = self.read_json(&format!("namaz/prayers/{key}.json"))?;
        let steps = self.read_json("namaz/steps.json")?;
        let surahs = self.read_json("namaz/surahs.json")?;
        let quotes = self.read_json("namaz/quotes.json")?;
        let resolved = steps::resolve(&prayer, &steps, &surahs, &quotes);
        let encoded = serde_json::to_string(&resolved).ok()?;
        self.cache.insert(cache_key, encoded.clone());
        Some(encoded)
    }
}

fn number_of(row: &Value) -> Option<i64> {
    row.get("hadithnumber").and_then(|value| {
        value
            .as_i64()
            .or_else(|| value.as_str().and_then(|text| text.parse().ok()))
    })
}

fn text_of(value: Option<&Value>) -> &str {
    value.and_then(Value::as_str).unwrap_or_default()
}

pub struct Core {
    inner: Mutex<Inner>,
}

impl Core {
    fn new() -> Self {
        Self {
            inner: Mutex::new(Inner::new()),
        }
    }

    fn lock(&self) -> MutexGuard<'_, Inner> {
        self.inner.lock().unwrap_or_else(|error| error.into_inner())
    }
}

fn into_c(value: Option<String>) -> *mut c_char {
    match value {
        Some(value) => CString::new(value)
            .map(CString::into_raw)
            .unwrap_or(std::ptr::null_mut()),
        None => std::ptr::null_mut(),
    }
}

fn json_string(value: Option<String>) -> *mut c_char {
    into_c(Some(value.unwrap_or_else(|| "{}".to_string())))
}

unsafe fn arg(value: *const c_char) -> Option<String> {
    if value.is_null() {
        return None;
    }
    CStr::from_ptr(value).to_str().ok().map(str::to_string)
}

#[no_mangle]
pub extern "C" fn library_core_new() -> *mut Core {
    Box::into_raw(Box::new(Core::new()))
}

/// # Safety
/// `core` must come from `library_core_new` and must not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn library_core_free(core: *mut Core) {
    if !core.is_null() {
        drop(Box::from_raw(core));
    }
}

/// # Safety
/// `value` must come from this library and must not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn library_core_free_string(value: *mut c_char) {
    if !value.is_null() {
        drop(CString::from_raw(value));
    }
}

#[no_mangle]
pub extern "C" fn library_core_version() -> *mut c_char {
    into_c(Some(env!("CARGO_PKG_VERSION").to_string()))
}

/// # Safety
/// `core` must be a valid handle and `dir` a NUL-terminated string.
#[no_mangle]
pub unsafe extern "C" fn library_core_set_data_dir(core: *mut Core, dir: *const c_char) -> i32 {
    let (Some(core), Some(dir)) = (core.as_ref(), arg(dir)) else {
        return 0;
    };
    if core.lock().set_data_dir(PathBuf::from(dir)) {
        1
    } else {
        0
    }
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_is_ready(core: *mut Core) -> i32 {
    let Some(core) = core.as_ref() else {
        return 0;
    };
    let inner = core.lock();
    i32::from(!inner.data_dir.as_os_str().is_empty())
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_data_dir(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    into_c(Some(core.lock().data_dir.to_string_lossy().into_owned()))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_quran_meta_json(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    json_string(core.lock().read("quran/meta.json"))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_sura_json(core: *mut Core, number: i32) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    if !(1..=114).contains(&number) {
        return std::ptr::null_mut();
    }
    json_string(core.lock().read(&format!("quran/suras/{number:03}.json")))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_hadith_meta_json(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    json_string(core.lock().read("hadith/meta.json"))
}

/// # Safety
/// `core` must be a valid handle and `id` a NUL-terminated string.
#[no_mangle]
pub unsafe extern "C" fn library_core_hadith_collection_json(
    core: *mut Core,
    id: *const c_char,
) -> *mut c_char {
    let (Some(core), Some(id)) = (core.as_ref(), arg(id)) else {
        return std::ptr::null_mut();
    };
    if !id
        .chars()
        .all(|ch| ch.is_ascii_lowercase() || ch.is_ascii_digit() || ch == '-')
    {
        return std::ptr::null_mut();
    }
    json_string(core.lock().hadith_collection(&id))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_namaz_steps_json(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    json_string(core.lock().read("namaz/steps.json"))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_namaz_quotes_json(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    json_string(core.lock().read("namaz/quotes.json"))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_namaz_surahs_json(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    json_string(core.lock().read("namaz/surahs.json"))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_namaz_i18n_json(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    json_string(core.lock().read("namaz/i18n/ru.json"))
}

/// # Safety
/// `core` must be a valid handle and `key` a NUL-terminated string.
#[no_mangle]
pub unsafe extern "C" fn library_core_namaz_prayer_json(
    core: *mut Core,
    key: *const c_char,
) -> *mut c_char {
    let (Some(core), Some(key)) = (core.as_ref(), arg(key)) else {
        return std::ptr::null_mut();
    };
    if !key
        .chars()
        .all(|ch| ch.is_ascii_lowercase() || ch == '_' || ch == '-')
    {
        return std::ptr::null_mut();
    }
    json_string(core.lock().read(&format!("namaz/prayers/{key}.json")))
}

/// # Safety
/// `core` must be a valid handle and `key` a NUL-terminated string.
#[no_mangle]
pub unsafe extern "C" fn library_core_resolve_prayer_json(
    core: *mut Core,
    key: *const c_char,
) -> *mut c_char {
    let (Some(core), Some(key)) = (core.as_ref(), arg(key)) else {
        return std::ptr::null_mut();
    };
    json_string(core.lock().resolve_prayer(&key))
}

/// # Safety
/// `core` must be a valid handle.
#[no_mangle]
pub unsafe extern "C" fn library_core_prefs_json(core: *mut Core) -> *mut c_char {
    let Some(core) = core.as_ref() else {
        return std::ptr::null_mut();
    };
    let value = core.lock().prefs.json();
    json_string(serde_json::to_string(&value).ok())
}

/// # Safety
/// `core` must be a valid handle and both strings NUL-terminated.
#[no_mangle]
pub unsafe extern "C" fn library_core_set_pref(
    core: *mut Core,
    key: *const c_char,
    value: *const c_char,
) -> i32 {
    let (Some(core), Some(key), Some(value)) = (core.as_ref(), arg(key), arg(value)) else {
        return 0;
    };
    core.lock().prefs.set(&key, &value);
    1
}

/// # Safety
/// `core` must be a valid handle and `key` NUL-terminated.
#[no_mangle]
pub unsafe extern "C" fn library_core_remove_pref(core: *mut Core, key: *const c_char) -> i32 {
    let (Some(core), Some(key)) = (core.as_ref(), arg(key)) else {
        return 0;
    };
    core.lock().prefs.remove(&key);
    1
}

#[cfg(test)]
mod tests {
    use super::*;

    fn test_core() -> Core {
        let core = Core::new();
        let dir = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../assets/data");
        assert!(core.lock().set_data_dir(dir));
        core
    }

    #[test]
    fn loads_quran_and_hadith_meta() {
        let core = test_core();
        let meta: Value =
            serde_json::from_str(&core.lock().read("quran/meta.json").expect("quran meta"))
                .unwrap();
        assert_eq!(meta.as_array().unwrap().len(), 114);

        let hadith: Value =
            serde_json::from_str(&core.lock().read("hadith/meta.json").expect("hadith meta"))
                .unwrap();
        assert_eq!(hadith["collections"].as_array().unwrap().len(), 9);
    }

    #[test]
    fn merges_hadith_editions() {
        let core = test_core();
        let text = core.lock().hadith_collection("nawawi").expect("collection");
        let value: Value = serde_json::from_str(&text).unwrap();
        let rows = value["rows"].as_array().unwrap();
        assert!(!rows.is_empty());
        assert!(rows
            .iter()
            .any(|row| !row["ru"].as_str().unwrap_or("").is_empty()));
        assert_eq!(value["hasRussian"], true);
    }

    #[test]
    fn resolves_a_prayer() {
        let core = test_core();
        let text = core.lock().resolve_prayer("fajr").expect("resolved");
        let value: Value = serde_json::from_str(&text).unwrap();
        let list = value.as_array().unwrap();
        assert!(!list.is_empty());
        assert!(list.iter().any(|step| step["rakat"] == "Ракаат 2"));
    }

    #[test]
    fn rejects_path_traversal() {
        let core = test_core();
        assert!(core.lock().hadith_collection("../quran/meta").is_none());
        assert!(core.lock().resolve_prayer("../steps").is_none());
    }
}
