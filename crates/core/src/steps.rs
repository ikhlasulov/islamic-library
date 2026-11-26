//! Resolution of a prayer definition into displayable steps.
//!
//! This is a port of the web build's `resolvePrayer()`: a prayer references
//! shared step templates by id, `{placeholders}` are filled from the quotes,
//! the prayer parameters and the selected sura, and the rakat counter grows on
//! every "continuation" template.

use serde_json::{json, Map, Value};
use std::collections::HashMap;

/// Illustration file stem per step image key (web `IMAGE_FILES` map).
fn image_file(key: &str) -> Option<&'static str> {
    Some(match key {
        "straight" => "straight",
        "takbir" => "takbir",
        "qiyom" => "qiyom",
        "ruku" => "ruku",
        "sajda" => "sajda",
        "jalsa" => "jalsa",
        "jalsa-tashahhud" => "jalsa-tashahhud",
        "jalsa-legs" => "jalsa-legs",
        // Backwards compatibility: the old single image of the left turn.
        "salam" => "salam-left",
        "salam-right" => "salam-right",
        "salam-left" => "salam-left",
        "dua" => "dua",
        _ => return None,
    })
}

fn string(value: Option<&Value>) -> String {
    value
        .and_then(Value::as_str)
        .unwrap_or_default()
        .to_string()
}

fn fill_template(text: &str, params: &Map<String, Value>) -> String {
    let mut current = text.to_string();
    for _ in 0..8 {
        let mut next = String::with_capacity(current.len());
        let mut rest = current.as_str();
        let mut changed = false;
        while let Some(open) = rest.find('{') {
            next.push_str(&rest[..open]);
            let after = &rest[open + 1..];
            if let Some(close) = after.find('}') {
                let key = &after[..close];
                if let Some(value) = params.get(key).and_then(Value::as_str) {
                    next.push_str(value);
                    changed = true;
                    rest = &after[close + 1..];
                    continue;
                }
            }
            next.push('{');
            rest = after;
        }
        next.push_str(rest);
        if !changed || next == current {
            current = next;
            break;
        }
        current = next;
    }
    current
}

/// Build the display list for one prayer.
///
/// `steps`, `surahs` and `quotes` are the raw JSON documents from the data
/// drop; `prayer` is the prayer document itself.
pub fn resolve(prayer: &Value, steps: &Value, surahs: &Value, quotes: &Value) -> Value {
    let templates: HashMap<&str, &Value> = steps
        .as_array()
        .map(|items| {
            items
                .iter()
                .filter_map(|item| item.get("id").and_then(Value::as_str).map(|id| (id, item)))
                .collect()
        })
        .unwrap_or_default();

    let surah_items: Vec<&Value> = surahs
        .as_array()
        .map(|items| items.iter().collect())
        .unwrap_or_default();

    let mut params: Map<String, Value> = Map::new();
    if let Some(object) = quotes.as_object() {
        params.extend(object.clone());
    }
    params.insert(
        "prayer_name".into(),
        Value::String(string(prayer.get("name"))),
    );
    params.insert(
        "rakaats".into(),
        Value::String(
            prayer
                .get("rakaats")
                .map(|value| value.to_string())
                .unwrap_or_default(),
        ),
    );
    for key in ["type_label", "surah_note", "recite_early", "recite_late"] {
        params.insert(key.into(), Value::String(string(prayer.get(key))));
    }
    let fatiha = surah_items
        .iter()
        .find(|item| item.get("id").and_then(Value::as_str) == Some("al_fatiha"))
        .and_then(|item| item.get("text"))
        .and_then(Value::as_str)
        .unwrap_or_default();
    params.insert("surah_al_fatiha".into(), Value::String(fatiha.to_string()));

    let mut result = Vec::new();
    let mut rakat = 1i64;

    let refs = prayer
        .get("steps")
        .and_then(Value::as_array)
        .cloned()
        .unwrap_or_default();

    for reference in refs {
        let (id, surah_key) = match &reference {
            Value::String(id) => (id.as_str(), None),
            Value::Object(object) => (
                object.get("id").and_then(Value::as_str).unwrap_or_default(),
                object.get("surah").and_then(Value::as_str),
            ),
            _ => continue,
        };
        let Some(template) = templates.get(id) else {
            continue;
        };
        if id == "qiyam_continuation" || id == "qiyam_fard_continuation" {
            rakat += 1;
        }

        let mut step_params = params.clone();
        if let Some(surah_key) = surah_key {
            if let Some(surah) = surah_items
                .iter()
                .find(|item| item.get("id").and_then(Value::as_str) == Some(surah_key))
            {
                step_params.insert(
                    "surah_name".into(),
                    Value::String(string(surah.get("name"))),
                );
                step_params.insert(
                    "surah_extra".into(),
                    Value::String(string(surah.get("text"))),
                );
            }
        }

        let image_keys: Vec<&str> = match template.get("image") {
            Some(Value::Array(items)) => items.iter().filter_map(Value::as_str).collect(),
            Some(Value::String(value)) => vec![value.as_str()],
            _ => Vec::new(),
        };
        let images: Vec<Value> = image_keys
            .into_iter()
            .filter_map(image_file)
            .map(|name| Value::String(name.to_string()))
            .collect();

        let messages: Vec<Value> = template
            .get("messages")
            .and_then(Value::as_array)
            .map(|items| {
                items
                    .iter()
                    .map(|message| {
                        let kind = message.get("type").and_then(Value::as_i64).unwrap_or(1);
                        json!({
                            "type": if kind == 2 { 2 } else { 1 },
                            "text": fill_template(&string(message.get("text")), &step_params),
                        })
                    })
                    .collect()
            })
            .unwrap_or_default();

        result.push(json!({
            "title": string(template.get("title")),
            "titleInfo": string(template.get("title_info")),
            "images": images,
            "imageLayout": if template.get("image_layout").and_then(Value::as_str) == Some("vertical") {
                "vertical"
            } else {
                "horizontal"
            },
            "rakat": format!("Ракаат {rakat}"),
            "messages": messages,
        }));
    }

    Value::Array(result)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    #[test]
    fn fills_repeated_placeholders() {
        let mut params = Map::new();
        params.insert("a".into(), Value::String("{b}".into()));
        params.insert("b".into(), Value::String("ok".into()));
        assert_eq!(fill_template("{a}", &params), "ok");
        assert_eq!(fill_template("x {missing} y", &params), "x {missing} y");
    }

    #[test]
    fn resolves_fajr_from_real_data() {
        let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../assets/data/namaz");
        let read = |name: &str| -> Value {
            serde_json::from_str(&fs::read_to_string(root.join(name)).unwrap()).unwrap()
        };
        let prayer = read("prayers/fajr.json");
        let steps = read("steps.json");
        let surahs = read("surahs.json");
        let quotes = read("quotes.json");
        let resolved = resolve(&prayer, &steps, &surahs, &quotes);
        let list = resolved.as_array().unwrap();
        assert!(!list.is_empty());
        assert!(list
            .iter()
            .any(|step| step["rakat"].as_str() == Some("Ракаат 2")));
        assert!(list.iter().all(|step| step["title"].as_str().is_some()));
    }
}
