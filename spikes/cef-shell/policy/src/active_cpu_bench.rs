//! M0052/FORTRESS ZERO ACTIVE: public benchmark facade over the real storage
//! operations used during active browsing. Synthetic profiles only.
use crate::storage::Store;
use std::path::Path;

pub struct Bench {
    store: Store,
}

pub fn prepare(directory: &Path, seed: usize) -> Bench {
    let mut store = Store::open(directory).expect("open synthetic store");
    for i in 0..seed {
        store
            .visit(&format!("https://example.com/{i}"), "synthetic")
            .expect("seed visit");
    }
    store
        .toggle("https://example.com/0", "synthetic")
        .expect("seed bookmark");
    Bench { store }
}

impl Bench {
    pub fn visit(&self, url: &str) {
        let _ = self.store.visit(url, "synthetic");
    }
    pub fn bookmarked(&self, url: &str) -> bool {
        self.store.bookmarked(url).unwrap_or(false)
    }
    pub fn list(&self) -> usize {
        self.store
            .list(true, i64::MAX, "")
            .map(|r| r.len())
            .unwrap_or(0)
    }
    pub fn suggest(&self) -> usize {
        self.store.suggest("example").map(|r| r.len()).unwrap_or(0)
    }
}
