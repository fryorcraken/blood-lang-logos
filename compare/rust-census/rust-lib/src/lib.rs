//! The census of `modules/census`, in Rust: the same contract and behaviour, for comparison.

use std::collections::{BTreeMap, BTreeSet};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Arc;

include!(concat!(env!("CARGO_MANIFEST_DIR"), "/generated/provider_gen.rs"));

#[derive(Default)]
struct Census {
    changes: Arc<AtomicU64>,
}

impl RustCensusModule for Census {
    fn on_context_ready(&mut self, _ctx: &RustModuleContext) {
        let events = match modules().modules_state.on_module_state_changed() {
            Ok(events) => events,
            Err(e) => return eprintln!("[rust_census] cannot watch modules_state: {e}"),
        };
        let changes = Arc::clone(&self.changes);
        std::thread::spawn(move || {
            for event in events {
                if let Some(e) = modules_state::ModulesStateClient::decode_module_state_changed(&event) {
                    let n = changes.fetch_add(1, Ordering::SeqCst) + 1;
                    emit_changed(&e.module, &e.new_state, n);
                }
            }
        });
    }

    // The generated trait gives these methods no way to fail, so an answer that never came is empty.
    fn summary(&mut self) -> Summary {
        let changes = self.changes.load(Ordering::SeqCst);
        summarise(&census(records()), changes)
    }

    fn modules(&mut self, filter: Option<String>) -> Vec<Entry> {
        let wanted = filter.unwrap_or_default().to_ascii_lowercase();
        let mut entries = census(records());
        entries.retain(|e| e.name.to_ascii_lowercase().contains(&wanted));
        entries
    }

    fn find(&mut self, name: String) -> Option<Entry> {
        census(records()).into_iter().find(|e| e.name == name)
    }
}

fn records() -> Vec<modules_state::ModuleRecord> {
    match modules().modules_state.list_modules() {
        Ok(listing) => listing.modules,
        Err(e) => {
            eprintln!("[rust_census] list_modules: {e}");
            Vec::new()
        }
    }
}

fn summarise(entries: &[Entry], changes: u64) -> Summary {
    let known: BTreeSet<&str> = entries.iter().map(|e| e.name.as_str()).collect();
    let missing: BTreeSet<&str> = entries
        .iter()
        .flat_map(|e| e.dependencies.iter().map(String::as_str))
        .filter(|d| !known.contains(d))
        .collect();
    Summary {
        total: entries.len() as u64,
        running: entries.iter().filter(|e| e.state == "loaded" || e.state == "ready").count() as u64,
        most_used: entries.first().filter(|e| !e.dependents.is_empty()).map(|e| e.name.clone()),
        missing: missing.into_iter().map(str::to_owned).collect(),
        changes,
    }
}

/// Every known module with its dependents, the most used first and then by name.
fn census(records: Vec<modules_state::ModuleRecord>) -> Vec<Entry> {
    let mut dependents: BTreeMap<String, Vec<String>> = BTreeMap::new();
    for r in &records {
        for d in &r.dependencies {
            dependents.entry(d.clone()).or_default().push(r.module.clone());
        }
    }
    let mut entries: Vec<Entry> = records
        .into_iter()
        .map(|r| Entry {
            dependents: dependents.remove(&r.module).unwrap_or_default(),
            name: r.module,
            r#type: r.r#type,
            version: r.version,
            state: r.state,
            dependencies: r.dependencies,
        })
        .collect();
    entries.sort_by(|a, b| b.dependents.len().cmp(&a.dependents.len()).then_with(|| a.name.cmp(&b.name)));
    entries
}

#[no_mangle]
pub extern "Rust" fn logos_module_install() {
    install::<Census>();
}
