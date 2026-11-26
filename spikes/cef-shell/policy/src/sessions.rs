use rusqlite::{params, Connection, OptionalExtension};
use serde::{Deserialize, Serialize};

use crate::storage::web_address;

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct Session {
    pub urls: Vec<String>,
    pub active: usize,
    #[serde(default)]
    pub titles: Vec<String>,
}

impl Session {
    pub fn validate(&self) -> bool {
        !self.urls.is_empty()
            && self.urls.len() <= 64
            && self.active < self.urls.len()
            && (self.titles.is_empty() || self.titles.len() == self.urls.len())
            && self
                .titles
                .iter()
                .all(|title| title.chars().count() <= 240 && !title.chars().any(char::is_control))
            && self
                .urls
                .iter()
                .all(|url| url.is_empty() || (url.len() <= 8192 && web_address(url)))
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

    #[test]
    fn retains_order_active_and_previous_after_current_changes() {
        let mut db = database();
        let first = Session {
            urls: vec!["https://example.com/".into(), "".into()],
            active: 1,
            titles: vec![],
        };
        save(&mut db, &first).unwrap();
        assert_eq!(load(&mut db, true).unwrap(), (Some(first.clone()), true));
        let next = Session {
            urls: vec!["https://www.wikipedia.org/".into()],
            active: 0,
            titles: vec![],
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
            titles: vec![],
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
                    titles: vec![]
                }
            )
            .is_err());
        }
        assert!(save(
            &mut db,
            &Session {
                urls: vec!["".into()],
                active: 1,
                titles: vec![]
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
            titles: vec![],
        };
        save(&mut db, &session).unwrap();
        set_restore(&db, false).unwrap();
        assert_eq!(load(&mut db, true).unwrap(), (Some(session), false));
    }
}
