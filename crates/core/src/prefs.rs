//! Persistent preferences.
//!
//! The web build kept reading preferences in `localStorage`; the native build
//! stores the same keys in `$XDG_CONFIG_HOME/islamic-library/config.json`.
//! Values are strings, matching `localStorage` semantics, so old exports can
//! be imported later without a schema change.

use serde_json::{Map, Value};
use std::fs;
use std::path::PathBuf;

pub struct Prefs {
    path: PathBuf,
    values: Map<String, Value>,
}

impl Prefs {
    pub fn load() -> Self {
        let path = config_path();
        let values = fs::read(&path)
            .ok()
            .and_then(|bytes| serde_json::from_slice::<Map<String, Value>>(&bytes).ok())
            .unwrap_or_default();
        Self { path, values }
    }

    pub fn json(&self) -> Value {
        Value::Object(self.values.clone())
    }

    pub fn set(&mut self, key: &str, value: &str) {
        self.values
            .insert(key.to_string(), Value::String(value.to_string()));
        self.save();
    }

    pub fn remove(&mut self, key: &str) {
        self.values.remove(key);
        self.save();
    }

    fn save(&self) {
        if let Some(parent) = self.path.parent() {
            let _ = fs::create_dir_all(parent);
        }
        let Ok(bytes) = serde_json::to_vec_pretty(&Value::Object(self.values.clone())) else {
            return;
        };
        let tmp = self
            .path
            .with_extension(format!("json.tmp{}", std::process::id()));
        if fs::write(&tmp, bytes).is_ok() {
            let _ = fs::rename(&tmp, &self.path);
        }
    }
}

fn config_path() -> PathBuf {
    if let Ok(dir) = std::env::var("ISLAMIC_LIBRARY_CONFIG_DIR") {
        if !dir.is_empty() {
            return PathBuf::from(dir).join("config.json");
        }
    }
    let base = std::env::var("XDG_CONFIG_HOME")
        .ok()
        .filter(|value| !value.is_empty())
        .map(PathBuf::from)
        .or_else(|| {
            std::env::var("HOME")
                .ok()
                .map(|home| PathBuf::from(home).join(".config"))
        })
        .unwrap_or_else(|| PathBuf::from("."));
    base.join("islamic-library").join("config.json")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn roundtrip() {
        let dir = std::env::temp_dir().join(format!(
            "islamic-library-prefs-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        std::env::set_var("ISLAMIC_LIBRARY_CONFIG_DIR", &dir);
        let mut prefs = Prefs::load();
        prefs.set("qo_last_sura", "12");
        prefs.set("theme", "dark");
        assert_eq!(prefs.json()["qo_last_sura"], "12");

        let reloaded = Prefs::load();
        assert_eq!(reloaded.json()["theme"], "dark");

        prefs.remove("theme");
        let reloaded = Prefs::load();
        assert!(reloaded.json().get("theme").is_none());
        let _ = fs::remove_dir_all(&dir);
        std::env::remove_var("ISLAMIC_LIBRARY_CONFIG_DIR");
    }
}
