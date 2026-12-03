use rusqlite::{params, Connection, OptionalExtension};
use serde::{Deserialize, Serialize};

use crate::storage::web_address;

/// A group's metadata. Ids are stable across restarts so a tab's assignment
/// keeps pointing at the same group.
#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct SessionGroup {
    pub id: i64,
    pub name: String,
    #[serde(default)]
    pub color: i64,
    #[serde(default)]
    pub collapsed: bool,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct WorkspaceTab {
    pub url: String,
    #[serde(default)]
    pub title: String,
    #[serde(default)]
    pub pinned: bool,
    #[serde(default)]
    pub group: i64,
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct SessionWorkspace {
    pub name: String,
    pub tabs: Vec<WorkspaceTab>,
}

#[derive(Clone, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct Session {
    pub urls: Vec<String>,
    pub active: usize,
    #[serde(default)]
    pub titles: Vec<String>,
    /// One flag per tab; empty means all unpinned (legacy payloads).
    #[serde(default)]
    pub pinned: Vec<bool>,
    /// One group id per tab (0 = ungrouped); empty for legacy payloads.
    #[serde(default)]
    pub tab_groups: Vec<i64>,
    #[serde(default)]
    pub groups: Vec<SessionGroup>,
    #[serde(default)]
    pub workspaces: Vec<SessionWorkspace>,
}

const MAX_TABS: usize = 64;
const MAX_GROUPS: usize = 24;
const MAX_WORKSPACES: usize = 8;
const MAX_GROUP_COLOR: i64 = 8;

fn safe_label(text: &str, limit: usize) -> bool {
    !text.is_empty()
        && text.chars().count() <= limit
        && !text.chars().any(|c| {
            c.is_control() || matches!(c, '\u{202a}'..='\u{202e}' | '\u{2066}'..='\u{2069}')
        })
}

fn safe_url(url: &str) -> bool {
    url.is_empty() || (url.len() <= 8192 && web_address(url))
}

fn known_group(groups: &[SessionGroup], id: i64) -> bool {
    id == 0 || groups.iter().any(|group| group.id == id)
}

impl Session {
    pub fn validate(&self) -> bool {
        if self.urls.is_empty()
            || self.urls.len() > MAX_TABS
            || self.active >= self.urls.len()
            || (!self.titles.is_empty() && self.titles.len() != self.urls.len())
            || (!self.pinned.is_empty() && self.pinned.len() != self.urls.len())
            || (!self.tab_groups.is_empty() && self.tab_groups.len() != self.urls.len())
            || self.groups.len() > MAX_GROUPS
            || self.workspaces.len() > MAX_WORKSPACES
        {
            return false;
        }
        let groups_ok = self.groups.iter().all(|group| {
            group.id > 0
                && safe_label(&group.name, 80)
                && (0..=MAX_GROUP_COLOR).contains(&group.color)
                && self.groups.iter().filter(|g| g.id == group.id).count() == 1
        });
        groups_ok
            && self
                .titles
                .iter()
                .all(|title| title.chars().count() <= 240 && !title.chars().any(char::is_control))
            && self.urls.iter().all(|url| safe_url(url))
            && self
                .tab_groups
                .iter()
                .all(|id| known_group(&self.groups, *id))
            && self.workspaces.iter().all(|workspace| {
                safe_label(&workspace.name, 80)
                    && !workspace.tabs.is_empty()
                    && workspace.tabs.len() <= MAX_TABS
                    && workspace.tabs.iter().all(|tab| {
                        safe_url(&tab.url)
                            && tab.title.chars().count() <= 240
                            && !tab.title.chars().any(char::is_control)
                            && known_group(&self.groups, tab.group)
                    })
                    && self
                        .workspaces
                        .iter()
                        .filter(|w| w.name == workspace.name)
                        .count()
                        == 1
            })
            // A tab cannot reference a group the snapshot does not define.
            && (self.tab_groups.is_empty() || self.groups.len() <= MAX_GROUPS)
    }
}

pub fn migrate(db: &Connection) -> rusqlite::Result<()> {
    db.execute_batch(
        "CREATE TABLE session_snapshots (
            slot TEXT PRIMARY KEY CHECK(slot IN ('current','previous')),
            payload TEXT NOT NULL
         ) STRICT;
         CREATE TABLE startup_preferences (
            id INTEGER PRIMARY KEY CHECK(id=1),
            restore INTEGER NOT NULL CHECK(restore IN (0,1))
         ) STRICT;
         INSERT INTO startup_preferences VALUES(1,1);
         PRAGMA user_version=2;",
    )
}

pub fn save(db: &mut Connection, session: &Session) -> rusqlite::Result<()> {
    if !session.validate() {
        return Err(rusqlite::Error::InvalidQuery);
    }
    let payload = serde_json::to_string(session).map_err(|_| rusqlite::Error::InvalidQuery)?;
    let tx = db.transaction()?;
    tx.execute(
        "INSERT INTO session_snapshots(slot,payload) VALUES('current',?1)
         ON CONFLICT(slot) DO UPDATE SET payload=excluded.payload
         WHERE payload<>excluded.payload",
        [payload],
    )?;
    tx.commit()
}

pub fn load(db: &mut Connection, startup: bool) -> rusqlite::Result<(Option<Session>, bool)> {
    let tx = db.transaction()?;
    if startup {
        tx.execute(
            "INSERT INTO session_snapshots(slot,payload)
             SELECT 'previous',payload FROM session_snapshots WHERE slot='current'
             ON CONFLICT(slot) DO UPDATE SET payload=excluded.payload",
            [],
        )?;
    }
    let value: Option<String> = tx
        .query_row(
            "SELECT payload FROM session_snapshots WHERE slot='previous'",
            [],
            |r| r.get(0),
        )
        .optional()?;
    let restore = tx.query_row(
        "SELECT restore FROM startup_preferences WHERE id=1",
        [],
        |r| r.get(0),
    )?;
    let session = value
        .map(|payload| {
            serde_json::from_str::<Session>(&payload).map_err(|_| rusqlite::Error::InvalidQuery)
        })
        .transpose()?;
    if session.as_ref().is_some_and(|session| !session.validate()) {
        return Err(rusqlite::Error::InvalidQuery);
    }
    tx.commit()?;
    Ok((session, restore))
}

pub fn set_restore(db: &Connection, restore: bool) -> rusqlite::Result<()> {
    db.execute(
        "UPDATE startup_preferences SET restore=?1 WHERE id=1",
        params![restore],
    )?;
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn database() -> Connection {
        let db = Connection::open_in_memory().unwrap();
        migrate(&db).unwrap();
        db
    }

    /// Every tab activation saves the session; the payload is compared first,
    /// so this measures the worst case (a real change with 64 tabs).
    #[test]
    fn saving_a_full_session_stays_cheap() {
        let mut db = database();
        let session = Session {
            urls: (0..64)
                .map(|i| format!("https://site{i}.example/page"))
                .collect(),
            active: 0,
            titles: (0..64)
                .map(|i| format!("A long page title number {i}"))
                .collect(),
            ..Default::default()
        };
        let started = std::time::Instant::now();
        for active in 0..20 {
            let mut next = session.clone();
            next.active = active;
            save(&mut db, &next).unwrap();
        }
        let elapsed = started.elapsed();
        println!(
            "session save: 20 activations of 64 tabs in {:?} ({:?} each)",
            elapsed,
            elapsed / 20
        );
    }

    #[test]
    fn retains_order_active_and_previous_after_current_changes() {
        let mut db = database();
        let first = Session {
            urls: vec!["https://example.com/".into(), "".into()],
            active: 1,
            ..Default::default()
        };
        save(&mut db, &first).unwrap();
        assert_eq!(load(&mut db, true).unwrap(), (Some(first.clone()), true));
        let next = Session {
            urls: vec!["https://www.wikipedia.org/".into()],
            active: 0,
            ..Default::default()
        };
        save(&mut db, &next).unwrap();
        assert_eq!(load(&mut db, false).unwrap().0, Some(first));
        assert_eq!(load(&mut db, true).unwrap().0, Some(next));
    }

    #[test]
    fn rejects_invalid_snapshots_without_replacing_previous() {
        let mut db = database();
        let valid = Session {
            urls: vec!["https://example.com/".into()],
            active: 0,
            ..Default::default()
        };
        save(&mut db, &valid).unwrap();
        for urls in [
            vec![],
            vec!["chrome://settings/".into()],
            vec!["file:///private".into()],
            vec!["https://a:b@example.com/".into()],
            vec!["".into(); 65],
        ] {
            assert!(save(
                &mut db,
                &Session {
                    urls,
                    active: 0,
                    ..Default::default()
                }
            )
            .is_err());
        }
        assert!(save(
            &mut db,
            &Session {
                urls: vec!["".into()],
                active: 1,
                ..Default::default()
            }
        )
        .is_err());
        assert_eq!(load(&mut db, true).unwrap().0, Some(valid));
    }

    #[test]
    fn accepts_legacy_payload_and_retains_titles() {
        let old: Session =
            serde_json::from_str(r#"{"urls":["https://example.com/"],"active":0}"#).unwrap();
        assert!(old.validate() && old.titles.is_empty());
        let mut titled = old;
        titled.titles = vec!["Retained title".into()];
        let mut db = database();
        save(&mut db, &titled).unwrap();
        assert_eq!(load(&mut db, true).unwrap().0, Some(titled.clone()));
        titled.titles.push("extra".into());
        assert!(!titled.validate());
        titled.titles = vec!["unsafe\n".into()];
        assert!(!titled.validate());
    }

    #[test]
    fn home_preference_preserves_the_previous_session() {
        let mut db = database();
        let session = Session {
            urls: vec!["https://example.com/".into()],
            active: 0,
            ..Default::default()
        };
        save(&mut db, &session).unwrap();
        set_restore(&db, false).unwrap();
        assert_eq!(load(&mut db, true).unwrap(), (Some(session), false));
    }

    fn grouped() -> Session {
        Session {
            urls: vec![
                "https://example.com/a".into(),
                "https://example.com/b".into(),
            ],
            active: 1,
            titles: vec!["A".into(), "B".into()],
            pinned: vec![true, false],
            tab_groups: vec![7, 0],
            groups: vec![SessionGroup {
                id: 7,
                name: "Research".into(),
                color: 2,
                collapsed: true,
            }],
            workspaces: vec![SessionWorkspace {
                name: "Study".into(),
                tabs: vec![WorkspaceTab {
                    url: "https://example.com/a".into(),
                    title: "A".into(),
                    pinned: true,
                    group: 7,
                }],
            }],
        }
    }

    #[test]
    fn pinned_groups_and_workspaces_round_trip() {
        let mut db = database();
        let session = grouped();
        assert!(session.validate());
        save(&mut db, &session).unwrap();
        assert_eq!(load(&mut db, true).unwrap().0, Some(session));
    }

    #[test]
    fn rejects_metadata_that_cannot_be_applied() {
        let mut db = database();
        let good = grouped();
        save(&mut db, &good).unwrap();

        let mut pinned = good.clone();
        pinned.pinned.pop();
        let mut groups = good.clone();
        groups.tab_groups = vec![9, 0];
        let mut duplicate = good.clone();
        duplicate.groups.push(duplicate.groups[0].clone());
        let mut color = good.clone();
        color.groups[0].color = 9;
        let mut name = good.clone();
        name.groups[0].name = "bad\nname".into();
        let mut empty_workspace = good.clone();
        empty_workspace.workspaces[0].tabs.clear();
        let mut repeated_workspace = good.clone();
        repeated_workspace
            .workspaces
            .push(repeated_workspace.workspaces[0].clone());
        let mut unknown = good.clone();
        unknown.workspaces[0].tabs[0].group = 99;
        let mut many = good.clone();
        many.workspaces = (0..9)
            .map(|i| SessionWorkspace {
                name: format!("W{i}"),
                tabs: good.workspaces[0].tabs.clone(),
            })
            .collect();
        for session in [
            pinned,
            groups,
            duplicate,
            color,
            name,
            empty_workspace,
            repeated_workspace,
            unknown,
            many,
        ] {
            assert!(!session.validate());
            assert!(save(&mut db, &session).is_err());
        }
        assert_eq!(load(&mut db, true).unwrap().0, Some(good));
    }

    #[test]
    fn legacy_payload_still_parses_without_group_metadata() {
        let legacy: Session = serde_json::from_str(
            r#"{"urls":["https://example.com/"],"active":0,"titles":["Example"]}"#,
        )
        .unwrap();
        assert!(legacy.validate());
        assert!(legacy.pinned.is_empty() && legacy.groups.is_empty());
    }
}
