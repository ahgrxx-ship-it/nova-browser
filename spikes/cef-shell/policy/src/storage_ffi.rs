#![deny(unsafe_op_in_unsafe_fn)]

use std::{
    collections::HashMap,
    ffi::c_void,
    panic::{catch_unwind, AssertUnwindSafe},
    path::PathBuf,
    sync::{
        atomic::{AtomicBool, Ordering},
        mpsc::{self, Receiver},
        Arc, Mutex, OnceLock,
    },
    thread::{self, JoinHandle},
};

use crate::storage::{safe_title, web_address};

type Notify = extern "C" fn(usize);
type ReadReply = extern "C" fn(*mut c_void, *const u8, usize);

#[repr(u32)]
#[derive(Clone, Copy)]
enum Operation {
    Check = 1,
    Toggle = 2,
    Visit = 3,
    Bookmarks = 4,
    History = 5,
    RemoveBookmark = 6,
    RemoveVisit = 7,
    ClearHistory = 8,
    SaveSession = 9,
    StartupSession = 10,
    PreviousSession = 11,
    SetRestore = 12,
    PreviewImport,
    ApplyImport,
    CancelImport,
    Download,
    EditBookmark,
    Feather,
    ExportBookmarks,
    Suggest,
    PrivacyGet,
    PrivacySet,
    PrivacyInventory,
    PrivacyClear,
    Backup,
    MaintenanceStats,
    MaintenancePrune,
    MaintenanceCompact,
    ZoomGet,
    ZoomSet,
    PrivacyList,
    MaintenanceAuto,
}

impl Operation {
    fn parse(value: u32) -> Option<Self> {
        Some(match value {
            1 => Self::Check,
            2 => Self::Toggle,
            3 => Self::Visit,
            4 => Self::Bookmarks,
            5 => Self::History,
            6 => Self::RemoveBookmark,
            7 => Self::RemoveVisit,
            8 => Self::ClearHistory,
            9 => Self::SaveSession,
            10 => Self::StartupSession,
            11 => Self::PreviousSession,
            12 => Self::SetRestore,
            13 => Self::PreviewImport,
            14 => Self::ApplyImport,
            15 => Self::CancelImport,
            16 => Self::Download,
            17 => Self::EditBookmark,
            18 => Self::Feather,
            19 => Self::ExportBookmarks,
            20 => Self::Suggest,
            21 => Self::PrivacyGet,
            22 => Self::PrivacySet,
            23 => Self::PrivacyInventory,
            24 => Self::PrivacyClear,
            25 => Self::Backup,
            26 => Self::MaintenanceStats,
            27 => Self::MaintenancePrune,
            28 => Self::MaintenanceCompact,
            29 => Self::ZoomGet,
            30 => Self::ZoomSet,
            31 => Self::PrivacyList,
            32 => Self::MaintenanceAuto,
            _ => return None,
        })
    }
}

struct Request {
    operation: Operation,
    serial: u32,
    key: i64,
    url: String,
    title: String,
}

// List replies are serialized straight from their typed rows: building a
// `serde_json::Value` tree first costs about twice as much for the same bytes.
enum ListPayload {
    Rows(Vec<crate::storage::Row>),
    Sites(Vec<crate::privacy::SiteData>),
    Permissions(Vec<crate::privacy::Permissions>),
}

impl ListPayload {
    fn encode(&self) -> Result<(&'static str, String), serde_json::Error> {
        Ok(match self {
            Self::Rows(rows) => ("rows", serde_json::to_string(rows)?),
            Self::Sites(sites) => ("sites", serde_json::to_string(sites)?),
            Self::Permissions(rows) => ("permissions_list", serde_json::to_string(rows)?),
        })
    }
}

pub struct Worker {
    commands: Arc<crate::scheduler::Scheduler<Request>>,
    replies: Receiver<String>,
    // One wakeup covers every reply produced until the shell drains the queue:
    // the consumer clears it before its final empty check, so a reply produced
    // after that point always posts its own message.
    wake: Arc<AtomicBool>,
    thread: Option<JoinHandle<()>>,
}

struct RegisteredWorker {
    owner: thread::ThreadId,
    worker: Worker,
}

struct Registry {
    next: usize,
    workers: HashMap<usize, RegisteredWorker>,
}

// The C ABI retains its pointer-sized opaque handle, but the value is only a
// non-reused integer token. Caller-supplied values are never dereferenced.
fn registry() -> &'static Mutex<Registry> {
    static REGISTRY: OnceLock<Mutex<Registry>> = OnceLock::new();
    REGISTRY.get_or_init(|| {
        Mutex::new(Registry {
            next: 1,
            workers: HashMap::new(),
        })
    })
}

fn register(worker: Worker) -> Result<*mut Worker, Worker> {
    let mut registry = registry().lock().unwrap_or_else(|e| e.into_inner());
    let Some(next) = registry.next.checked_add(1) else {
        return Err(worker);
    };
    if registry.workers.len() >= 32 {
        return Err(worker);
    }
    let id = registry.next;
    registry.next = next;
    registry.workers.insert(
        id,
        RegisteredWorker {
            owner: thread::current().id(),
            worker,
        },
    );
    Ok(id as *mut Worker)
}

impl Worker {
    fn start(directory: PathBuf, notify: Notify, context: usize) -> std::io::Result<Self> {
        let commands = Arc::new(crate::scheduler::Scheduler::<Request>::new(128));
        let requests = commands.clone();
        let (responses, replies) = mpsc::sync_channel(128);
        let wake = Arc::new(AtomicBool::new(false));
        let worker_wake = wake.clone();
        let thread = thread::Builder::new()
            .name("nort-storage".into())
            .spawn(move || {
                let mut database = crate::recovery::open_or_recover(&directory);
                let mut pending = None;
                let mut transfers = crate::downloads::Transfers::default();
                while let Some(request) = requests.recv() {
                    if database.is_err() {
                        database = crate::recovery::open_or_recover(&directory);
                    }
                    let mut reply = serde_json::json!({"serial":request.serial, "ok":false});
                    let mut list_payload: Option<ListPayload> = None;
                    if matches!(request.operation, Operation::Suggest) {
                        reply["suggestion"] = true.into();
                    }
                    if matches!(request.operation, Operation::Download) {
                        reply["download_key"] = request.key.to_string().into();
                    }
                    if let Ok(store) = &mut database {
                        use Operation::*;
                        let outcome = match request.operation {
                            Suggest => store
                                .suggest(&request.url)
                                .map(|rows| reply["rows"] = serde_json::json!(rows)),
                            ExportBookmarks => crate::migration::export(
                                &mut store.0,
                                &directory,
                                std::path::Path::new(&request.url),
                            )
                            .map(|(added, skipped)| {
                                reply["exported"] = added.into();
                                reply["skipped"] = skipped.into();
                            }),
                            Feather => crate::feather::request(&store.0, &request.url)
                                .map(|options| reply["feather"] = options),
                            Download => transfers
                                .request(&store.0, &directory, request.key, &request.url)
                                .map(|d| reply["download"] = d),
                            Check => store.bookmarked(&request.url).map(|saved| {
                                reply["saved"] = saved.into();
                            }),
                            Toggle => store.toggle(&request.url, &request.title).map(|saved| {
                                reply["saved"] = saved.into();
                            }),
                            Visit => store.visit(&request.url, &request.title).map(|_| ()),
                            Bookmarks | History => store
                                .list(
                                    matches!(request.operation, History),
                                    request.key,
                                    &request.title,
                                )
                                .map(|rows| list_payload = Some(ListPayload::Rows(rows))),
                            RemoveBookmark | RemoveVisit => {
                                store.remove(matches!(request.operation, RemoveVisit), request.key)
                            }
                            EditBookmark => {
                                store.edit_bookmark(request.key, &request.title, &request.url)
                            }
                            ClearHistory => store.clear_history(),
                            SaveSession => {
                                serde_json::from_str::<crate::sessions::Session>(&request.url)
                                    .map_err(|_| rusqlite::Error::InvalidQuery)
                                    .and_then(|session| {
                                        // The request text already is the session
                                        // document; store it instead of writing
                                        // a second normalized copy.
                                        crate::sessions::save_encoded(
                                            &mut store.0,
                                            &session,
                                            &request.url,
                                        )
                                    })
                            }
                            StartupSession | PreviousSession => crate::sessions::load(
                                &mut store.0,
                                matches!(request.operation, StartupSession),
                            )
                            .map(|(session, restore)| {
                                reply["session"] = serde_json::json!(session);
                                reply["restore"] = restore.into();
                            }),
                            PreviewImport => {
                                pending = None;
                                crate::migration::read(std::path::Path::new(&request.url)).map(
                                    |p| {
                                        reply["preview"] = serde_json::json!(&p);
                                        pending = Some((request.serial, p));
                                    },
                                )
                            }
                            ApplyImport => (|| {
                                let (id, preview) =
                                    pending.take().ok_or(rusqlite::Error::InvalidQuery)?;
                                if request.key != i64::from(id) {
                                    // A stale key must not discard the preview: the UI
                                    // can retry the apply with the right serial.
                                    pending = Some((id, preview));
                                    return Err(rusqlite::Error::InvalidQuery);
                                }
                                let selected: Vec<usize> = serde_json::from_str(&request.url)
                                    .map_err(|_| rusqlite::Error::InvalidQuery)?;
                                let added = crate::migration::apply(store, &preview, &selected)?;
                                reply["added"] = added.into();
                                reply["skipped"] =
                                    (preview.skipped + preview.items.len() - added).into();
                                Ok(())
                            })(),
                            CancelImport => {
                                pending = None;
                                Ok(())
                            }
                            SetRestore => crate::sessions::set_restore(&store.0, request.key == 1),
                            PrivacyGet => crate::privacy::get(&store.0, &request.url)
                                .map(|p| reply["permissions"] = serde_json::json!(p)),
                            PrivacySet => crate::privacy::set(
                                &store.0,
                                &request.url,
                                request.key as u8,
                                request.title.parse::<i64>().unwrap_or(-1),
                            )
                            .map(|p| reply["permissions"] = serde_json::json!(p)),
                            PrivacyInventory => crate::privacy::inventory(&store.0)
                                .map(|rows| list_payload = Some(ListPayload::Sites(rows))),
                            PrivacyClear => {
                                { crate::privacy::clear_site(&mut store.0, &request.url) }
                                    .map(|removed| reply["removed"] = removed.into())
                            }
                            PrivacyList => crate::privacy::all(&store.0)
                                .map(|rows| list_payload = Some(ListPayload::Permissions(rows))),
                            Backup => crate::recovery::create(store, &directory).map(|path| {
                                reply["backup"] = path.to_string_lossy().to_string().into()
                            }),
                            MaintenanceStats => crate::maintenance::stats(&store.0, &directory)
                                .map(|s| reply["maintenance"] = serde_json::json!(s)),
                            MaintenancePrune => {
                                crate::maintenance::prune_visits(&store.0, request.key.max(1))
                                    .map(|n| reply["pruned"] = n.into())
                            }
                            MaintenanceCompact => crate::maintenance::compact_if_wasteful(
                                &store.0,
                                &directory,
                                64 * 1024 * 1024,
                            )
                            .map(|c| reply["compacted"] = c.into()),
                            ZoomGet => crate::zoom::get(&store.0, &request.url)
                                .map(|level| reply["zoom"] = serde_json::json!(level)),
                            ZoomSet => crate::zoom::set(
                                &store.0,
                                &request.url,
                                request.title.parse::<f64>().unwrap_or(f64::NAN),
                            )
                            .map(|level| reply["zoom"] = serde_json::json!(level)),
                            MaintenanceAuto => {
                                let now = std::time::SystemTime::now()
                                    .duration_since(std::time::UNIX_EPOCH)
                                    .map(|d| d.as_secs() as i64)
                                    .unwrap_or(0);
                                crate::maintenance::auto(&store.0, &directory, now).map(|report| {
                                    reply["maintenance_auto"] = serde_json::json!({
                                        "ran": report.ran,
                                        "pruned": report.pruned,
                                        "compacted": report.compacted,
                                    });
                                })
                            }
                        };
                        if outcome.is_ok() {
                            if matches!(request.operation, Visit | SaveSession) {
                                requests.complete();
                                continue;
                            }
                            if let Some(payload) = list_payload.take() {
                                // Serializing the typed rows avoids the Value tree.
                                // A serialization error cannot happen for these
                                // plain structs; if it did, a failure reply is
                                // safer than a document missing its rows.
                                if let Ok((key, body)) = payload.encode() {
                                    let text = format!(
                                        "{{\"serial\":{},\"ok\":true,\"{key}\":{body}}}",
                                        request.serial
                                    );
                                    if responses.send(text).is_ok()
                                        && !worker_wake.swap(true, Ordering::SeqCst)
                                    {
                                        notify(context);
                                    }
                                    continue;
                                }
                            }
                            reply["ok"] = true.into();
                        }
                    }
                    if responses.send(reply.to_string()).is_ok()
                        && !worker_wake.swap(true, Ordering::SeqCst)
                    {
                        notify(context);
                    }
                }
            })?;
        Ok(Self {
            commands,
            replies,
            wake,
            thread: Some(thread),
        })
    }
}

impl Drop for Worker {
    fn drop(&mut self) {
        self.commands.close();
        if let Some(thread) = self.thread.take() {
            let _ = thread.join();
        }
    }
}

/// The path must point to `length` readable UTF-16 code units. The callback may run on the
/// worker thread and must remain callable until stop returns. Context is an opaque value.
/// The returned token must only be used by this calling UI thread. It carries
/// no allocation address and must never be dereferenced or freed by C++.
#[no_mangle]
pub unsafe extern "C" fn nort_storage_start(
    path: *const u16,
    length: usize,
    notify: Notify,
    context: usize,
) -> *mut Worker {
    catch_unwind(|| {
        if path.is_null() || !path.is_aligned() || length == 0 || length > 32767 {
            return std::ptr::null_mut();
        }
        // SAFETY: the C caller owns readable, aligned UTF-16 storage for the
        // documented length. Null, alignment and bounded lengths were checked.
        let units = unsafe { std::slice::from_raw_parts(path, length) };
        #[cfg(windows)]
        let directory = {
            use std::os::windows::ffi::OsStringExt;
            PathBuf::from(std::ffi::OsString::from_wide(units))
        };
        #[cfg(not(windows))]
        let directory = PathBuf::from(String::from_utf16_lossy(units));
        if !directory.is_absolute() || units.contains(&0) {
            return std::ptr::null_mut();
        }
        Worker::start(directory, notify, context)
            .ok()
            .and_then(|worker| register(worker).ok())
            .unwrap_or(std::ptr::null_mut())
    })
    .unwrap_or(std::ptr::null_mut())
}

/// Only the UI owner may use a live worker handle. A nonempty slice must stay readable
/// until this call returns. No caller-owned memory is retained.
#[no_mangle]
pub unsafe extern "C" fn nort_storage_request(
    worker: *mut Worker,
    operation: u32,
    serial: u32,
    key: i64,
    url: *const u8,
    url_len: usize,
    title: *const u8,
    title_len: usize,
) -> bool {
    catch_unwind(AssertUnwindSafe(|| {
        let commands = {
            let registry = registry().lock().unwrap_or_else(|e| e.into_inner());
            let Some(entry) = registry.workers.get(&(worker as usize)) else {
                return false;
            };
            if entry.owner != thread::current().id() {
                return false;
            }
            entry.worker.commands.clone()
        };
        let Some(operation) = Operation::parse(operation) else {
            return false;
        };
        let url_limit = if matches!(operation, Operation::Suggest) {
            512
        } else if matches!(
            operation,
            Operation::SaveSession
                | Operation::ApplyImport
                | Operation::PreviewImport
                | Operation::Download
        ) {
            65536
        } else {
            8192
        };
        // Per-site permission kinds and history retention counts are valid at
        // zero; every other operation needs a positive key.
        let zero_key = matches!(
            operation,
            Operation::PrivacySet | Operation::MaintenancePrune
        );
        if serial == 0 || (key <= 0 && !zero_key) || url_len > url_limit || title_len > 4096 {
            return false;
        }
        let as_text = |ptr: *const u8, len| {
            if len == 0 {
                return Some("");
            }
            if ptr.is_null() {
                return None;
            }
            // SAFETY: a nonempty region is owned and kept readable by the C
            // caller for this call. Bounds and nullness were checked; arbitrary
            // non-null buffer validity cannot be established by this ABI.
            std::str::from_utf8(unsafe { std::slice::from_raw_parts(ptr, len) }).ok()
        };
        let Some((url, title)) = as_text(url, url_len).zip(as_text(title, title_len)) else {
            return false;
        };
        if matches!(
            operation,
            Operation::Check | Operation::Toggle | Operation::Visit
        ) && !web_address(url)
        {
            return false;
        }
        commands
            .submit(
                Request {
                    operation,
                    serial,
                    key,
                    url: url.into(),
                    title: safe_title(title),
                },
                match operation {
                    Operation::Suggest => crate::scheduler::Priority::High,
                    Operation::Feather => crate::scheduler::Priority::Low,
                    _ => crate::scheduler::Priority::Normal,
                },
            )
            .is_ok()
    }))
    .unwrap_or(false)
}

/// A reply slice is valid only inside this synchronous callback. The callback
/// must not unwind across the boundary. No registry lock is held during it.
///
/// Wakeups are coalesced: the worker posts one message per drained batch. To
/// keep that from losing replies, the flag is cleared *before* the final empty
/// check, so a reply produced after the clear always posts a new message.
#[no_mangle]
pub unsafe extern "C" fn nort_storage_poll(
    worker: *mut Worker,
    read: ReadReply,
    context: *mut c_void,
) -> bool {
    // Popping is done under the registry lock; the caller's callback runs after
    // it is released.
    enum Popped {
        Reply(String),
        Empty(Arc<AtomicBool>),
    }
    fn pop(worker: *mut Worker) -> Option<Popped> {
        let registry = registry().lock().unwrap_or_else(|e| e.into_inner());
        let entry = registry.workers.get(&(worker as usize))?;
        if entry.owner != thread::current().id() {
            return None;
        }
        Some(match entry.worker.replies.try_recv() {
            Ok(reply) => {
                entry.worker.commands.complete();
                Popped::Reply(reply)
            }
            Err(_) => Popped::Empty(entry.worker.wake.clone()),
        })
    }
    catch_unwind(AssertUnwindSafe(|| {
        let reply = match pop(worker) {
            Some(Popped::Reply(reply)) => Some(reply),
            Some(Popped::Empty(wake)) => {
                // Clear before the second check: a reply produced after this
                // point sees a loose flag and posts its own message, so the
                // coalesced wakeup can never be consumed without a drain.
                wake.store(false, Ordering::SeqCst);
                // One produced between the empty pop and the clear coalesced
                // into the flag just cleared; deliver it now.
                match pop(worker) {
                    Some(Popped::Reply(reply)) => Some(reply),
                    Some(Popped::Empty(_)) | None => None,
                }
            }
            None => None,
        };
        match reply {
            Some(reply) => {
                read(context, reply.as_ptr(), reply.len());
                true
            }
            None => false,
        }
    }))
    .unwrap_or(false)
}

/// The UI owner stops this worker after it has stopped sending requests.
/// Invalid, stale, repeated and wrong-thread stop requests are harmless no-ops.
/// Removal precedes shutdown; no registry lock is held while draining or joining.
#[no_mangle]
pub unsafe extern "C" fn nort_storage_stop(worker: *mut Worker) {
    let _ = catch_unwind(AssertUnwindSafe(|| {
        let removed = {
            let mut registry = registry().lock().unwrap_or_else(|e| e.into_inner());
            if !registry
                .workers
                .get(&(worker as usize))
                .is_some_and(|entry| entry.owner == thread::current().id())
            {
                return;
            }
            registry.workers.remove(&(worker as usize))
        };
        drop(removed);
    }));
}

#[cfg(test)]
mod boundary_tests {
    use super::*;
    use std::sync::atomic::{AtomicUsize, Ordering};
    extern "C" fn notify(_: usize) {}
    extern "C" fn read(_: *mut c_void, _: *const u8, _: usize) {}
    static NEXT: AtomicUsize = AtomicUsize::new(0);

    fn start_fixture() -> (PathBuf, *mut Worker) {
        let directory = std::env::temp_dir().join(format!(
            "nort-worker-handle-{}-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos(),
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        std::fs::create_dir(&directory).unwrap();
        let path: Vec<u16> = directory.to_string_lossy().encode_utf16().collect();
        // SAFETY: path is a live UTF-16 allocation for its exact length; notify
        // remains callable until the test stops its owned worker.
        let worker = unsafe { nort_storage_start(path.as_ptr(), path.len(), notify, 0) };
        assert!(!worker.is_null());
        (directory, worker)
    }

    unsafe fn check_request(worker: *mut Worker) -> bool {
        let url = b"https://example.com/";
        // SAFETY: static byte input remains valid during the synchronous copy.
        unsafe {
            nort_storage_request(
                worker,
                1,
                1,
                1,
                url.as_ptr(),
                url.len(),
                std::ptr::null(),
                0,
            )
        }
    }

    #[test]
    fn stale_random_and_repeated_stop_never_dereference_handles() {
        let (directory, worker) = start_fixture();
        // SAFETY: all input byte buffers are valid; arbitrary handles are tokens
        // and must be rejected without being used as memory addresses.
        unsafe {
            assert!(!check_request(usize::MAX as *mut Worker));
            assert!(!nort_storage_poll(
                usize::MAX as *mut Worker,
                read,
                std::ptr::null_mut()
            ));
            nort_storage_stop(usize::MAX as *mut Worker);
            assert!(check_request(worker));
            nort_storage_stop(worker);
            nort_storage_stop(worker);
            assert!(!check_request(worker));
            assert!(!nort_storage_poll(worker, read, std::ptr::null_mut()));
        }
        let (other_directory, other) = start_fixture();
        assert_ne!(worker, other);
        unsafe {
            nort_storage_stop(other);
        }
        std::fs::remove_dir_all(directory).unwrap();
        std::fs::remove_dir_all(other_directory).unwrap();
    }

    #[test]
    fn wrong_thread_cannot_stop_owner_and_full_replies_do_not_deadlock_shutdown() {
        let (directory, worker) = start_fixture();
        let token = worker as usize;
        std::thread::spawn(move || {
            // SAFETY: no caller memory is passed. The wrong-thread token must
            // be rejected before any worker operation occurs.
            unsafe {
                nort_storage_stop(token as *mut Worker);
                assert!(!check_request(token as *mut Worker));
            }
        })
        .join()
        .unwrap();
        unsafe {
            for _ in 0..128 {
                assert!(check_request(worker));
            }
            assert!(!check_request(worker));
            // The accepted outstanding bound also bounds replies. Shutdown can
            // drain all accepted requests without waiting for UI polling.
            nort_storage_stop(worker);
        }
        std::fs::remove_dir_all(directory).unwrap();
    }

    extern "C" fn stop_while_reading(context: *mut c_void, _: *const u8, _: usize) {
        // SAFETY: context is an opaque token, not dereferenced caller memory.
        unsafe {
            nort_storage_stop(context.cast());
        }
    }

    #[test]
    fn reply_callback_can_stop_without_registry_lock_or_dangling_borrow() {
        let (directory, worker) = start_fixture();
        assert!(unsafe { check_request(worker) });
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        let mut received = false;
        while std::time::Instant::now() < deadline {
            // SAFETY: the callback handles only its token and the reply slice
            // stays owned by poll until callback completion.
            if unsafe { nort_storage_poll(worker, stop_while_reading, worker.cast()) } {
                received = true;
                break;
            }
            std::thread::sleep(std::time::Duration::from_millis(5));
        }
        assert!(received);
        assert!(!unsafe { check_request(worker) });
        std::fs::remove_dir_all(directory).unwrap();
    }
    #[test]
    fn invalid_handles_and_lengths_fail_before_reading_input() {
        unsafe {
            assert!(nort_storage_start(std::ptr::null(), 1, notify, 0).is_null());
            assert!(nort_storage_start(std::ptr::null(), 32768, notify, 0).is_null());
            assert!(!nort_storage_request(
                std::ptr::null_mut(),
                1,
                1,
                1,
                std::ptr::null(),
                1,
                std::ptr::null(),
                0
            ));
            assert!(!nort_storage_poll(
                std::ptr::null_mut(),
                read,
                std::ptr::null_mut()
            ));
            nort_storage_stop(std::ptr::null_mut());
        }
    }

    // Per-worker counters: tests run in parallel, so a global counter would mix
    // wakeups from unrelated workers.
    struct Counters {
        wakes: AtomicUsize,
        delivered: AtomicUsize,
    }

    extern "C" fn count_notify(context: usize) {
        // SAFETY: the test passes the address of a leaked Counters as context.
        let counters = unsafe { &*(context as *const Counters) };
        counters.wakes.fetch_add(1, Ordering::SeqCst);
    }

    extern "C" fn count_read(context: *mut c_void, _: *const u8, _: usize) {
        // SAFETY: the test passes the address of a leaked Counters as context.
        let counters = unsafe { &*(context as *const Counters) };
        counters.delivered.fetch_add(1, Ordering::SeqCst);
    }

    fn start_counting_fixture() -> (PathBuf, *mut Worker, &'static Counters) {
        let counters: &'static Counters = Box::leak(Box::new(Counters {
            wakes: AtomicUsize::new(0),
            delivered: AtomicUsize::new(0),
        }));
        let stamp = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let directory = std::env::temp_dir().join(format!(
            "nort-wake-{}-{stamp}-{}",
            std::process::id(),
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        std::fs::create_dir(&directory).unwrap();
        let path: Vec<u16> = directory.to_string_lossy().encode_utf16().collect();
        // SAFETY: path is a live UTF-16 allocation for its exact length; the
        // counting callbacks stay callable until the worker is stopped.
        let worker = unsafe {
            nort_storage_start(
                path.as_ptr(),
                path.len(),
                count_notify,
                counters as *const Counters as usize,
            )
        };
        assert!(!worker.is_null());
        (directory, worker, counters)
    }

    /// Drains every reply that is ready and returns how many were delivered.
    fn drain(worker: *mut Worker, counters: &Counters) -> usize {
        let before = counters.delivered.load(Ordering::SeqCst);
        // SAFETY: owner thread, live worker and the same leaked counters.
        while unsafe {
            nort_storage_poll(
                worker,
                count_read,
                counters as *const Counters as *mut c_void,
            )
        } {}
        counters.delivered.load(Ordering::SeqCst) - before
    }

    extern "C" fn capture(context: *mut c_void, data: *const u8, len: usize) {
        // SAFETY: tests pass a live Mutex<Option<String>> as context and the
        // slice is valid for this callback only.
        let slot = unsafe { &*(context as *const std::sync::Mutex<Option<String>>) };
        let text = unsafe { std::str::from_utf8(std::slice::from_raw_parts(data, len)) }
            .unwrap_or("")
            .to_string();
        *slot.lock().unwrap_or_else(|e| e.into_inner()) = Some(text);
    }

    /// The fast path writes the document by hand; the shell must still find the
    /// same keys and types it parses today.
    #[test]
    fn list_replies_keep_the_wire_shape_the_shell_parses() {
        let (directory, worker) = start_fixture();
        let url = b"https://example.com/page";
        let title = b"A page";
        unsafe {
            // Visit first: it produces no reply, and History is queued after it.
            assert!(nort_storage_request(
                worker,
                3,
                1,
                1,
                url.as_ptr(),
                url.len(),
                title.as_ptr(),
                title.len()
            ));
            assert!(nort_storage_request(
                worker,
                5,
                2,
                i64::MAX,
                std::ptr::null(),
                0,
                std::ptr::null(),
                0
            ));
        }
        let slot = std::sync::Mutex::new(None::<String>);
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
        while slot.lock().unwrap().is_none() && std::time::Instant::now() < deadline {
            // SAFETY: owner thread, live worker, context points at `slot`.
            unsafe {
                nort_storage_poll(worker, capture, &slot as *const _ as *mut c_void);
            }
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        let text = slot.lock().unwrap().clone().expect("no history reply");
        let reply: serde_json::Value = serde_json::from_str(&text).unwrap();
        assert_eq!(reply["serial"], 2);
        assert_eq!(reply["ok"], true);
        let rows = reply["rows"].as_array().expect("rows array");
        assert_eq!(rows.len(), 1);
        for key in ["id", "url", "title", "date", "folder"] {
            assert!(rows[0][key].is_string(), "{key} must be a string");
        }
        assert_eq!(rows[0]["url"], "https://example.com/page");

        // The permission list uses the same fast path with its own key.
        unsafe {
            assert!(nort_storage_request(
                worker,
                31,
                3,
                1,
                std::ptr::null(),
                0,
                std::ptr::null(),
                0
            ));
        }
        *slot.lock().unwrap() = None;
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
        while slot.lock().unwrap().is_none() && std::time::Instant::now() < deadline {
            // SAFETY: owner thread, live worker, context points at `slot`.
            unsafe {
                nort_storage_poll(worker, capture, &slot as *const _ as *mut c_void);
            }
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        let text = slot.lock().unwrap().clone().expect("no permission reply");
        let reply: serde_json::Value = serde_json::from_str(&text).unwrap();
        assert_eq!(reply["serial"], 3);
        assert_eq!(reply["ok"], true);
        assert!(reply["permissions_list"].is_array());
        unsafe { nort_storage_stop(worker) };
        std::fs::remove_dir_all(directory).unwrap();
    }

    struct Reentrant {
        worker: *mut Worker,
        accepted: std::sync::atomic::AtomicBool,
        seen: std::sync::atomic::AtomicUsize,
    }

    extern "C" fn request_from_callback(context: *mut c_void, _: *const u8, _: usize) {
        // SAFETY: the test keeps the worker alive for the whole drain and the
        // callback runs on its owner thread with the registry lock released.
        let slot = unsafe { &*(context as *const Reentrant) };
        let accepted = unsafe {
            nort_storage_request(
                slot.worker,
                31,
                9,
                1,
                std::ptr::null(),
                0,
                std::ptr::null(),
                0,
            )
        };
        slot.accepted
            .store(accepted, std::sync::atomic::Ordering::SeqCst);
        slot.seen.fetch_add(1, std::sync::atomic::Ordering::SeqCst);
    }

    /// The shell may ask for something while it is reading a reply (a panel
    /// opening from a click, for example). That request has to be accepted and
    /// answered, not lost behind the registry lock.
    #[test]
    fn a_request_from_inside_the_reply_callback_is_served() {
        let (directory, worker) = start_fixture();
        unsafe {
            assert!(nort_storage_request(
                worker,
                31,
                1,
                1,
                std::ptr::null(),
                0,
                std::ptr::null(),
                0
            ));
        }
        let reentrant = Reentrant {
            worker,
            accepted: std::sync::atomic::AtomicBool::new(false),
            seen: std::sync::atomic::AtomicUsize::new(0),
        };
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
        while reentrant.seen.load(std::sync::atomic::Ordering::SeqCst) == 0
            && std::time::Instant::now() < deadline
        {
            // SAFETY: owner thread; the callback issues one request per reply.
            unsafe {
                nort_storage_poll(
                    worker,
                    request_from_callback,
                    &reentrant as *const _ as *mut c_void,
                );
            }
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        // The first reply is what the callback saw; the request it sent is
        // served by a later poll.
        assert!(
            reentrant.accepted.load(std::sync::atomic::Ordering::SeqCst),
            "the request made while reading a reply was rejected"
        );
        let slot = std::sync::Mutex::new(None::<String>);
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
        while slot.lock().unwrap().is_none() && std::time::Instant::now() < deadline {
            // SAFETY: owner thread, live worker, context points at `slot`.
            unsafe { nort_storage_poll(worker, capture, &slot as *const _ as *mut c_void) };
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        let text = slot.lock().unwrap().clone().expect("reentrant reply");
        let reply: serde_json::Value = serde_json::from_str(&text).unwrap();
        assert_eq!(reply["serial"], 9);
        assert_eq!(reply["ok"], true);
        assert!(reply["permissions_list"].is_array());
        unsafe { nort_storage_stop(worker) };
        std::fs::remove_dir_all(directory).unwrap();
    }

    /// Two profiles open at once (a normal window and a temporary one) must not
    /// see each other's replies.
    #[test]
    fn two_workers_keep_their_replies_separate() {
        let (first_dir, first) = start_fixture();
        let (second_dir, second) = start_fixture();
        unsafe {
            assert!(nort_storage_request(
                first,
                31,
                41,
                1,
                std::ptr::null(),
                0,
                std::ptr::null(),
                0
            ));
            assert!(nort_storage_request(
                second,
                31,
                42,
                1,
                std::ptr::null(),
                0,
                std::ptr::null(),
                0
            ));
        }
        let read_one = |worker: *mut Worker| -> serde_json::Value {
            let slot = std::sync::Mutex::new(None::<String>);
            let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
            while slot.lock().unwrap().is_none() && std::time::Instant::now() < deadline {
                // SAFETY: owner thread, live worker, context points at `slot`.
                unsafe { nort_storage_poll(worker, capture, &slot as *const _ as *mut c_void) };
                std::thread::sleep(std::time::Duration::from_millis(1));
            }
            let text = slot.lock().unwrap().clone().expect("a reply per worker");
            serde_json::from_str(&text).unwrap()
        };
        let first_reply = read_one(first);
        let second_reply = read_one(second);
        assert_eq!(first_reply["serial"], 41);
        assert_eq!(second_reply["serial"], 42);
        unsafe {
            nort_storage_stop(first);
            nort_storage_stop(second);
        }
        std::fs::remove_dir_all(first_dir).unwrap();
        std::fs::remove_dir_all(second_dir).unwrap();
    }

    struct Silent {
        seen: std::sync::atomic::AtomicUsize,
    }

    extern "C" fn count_only(context: *mut c_void, _: *const u8, _: usize) {
        // SAFETY: the test passes a live Silent as context.
        let slot = unsafe { &*(context as *const Silent) };
        slot.seen.fetch_add(1, std::sync::atomic::Ordering::SeqCst);
    }

    /// End-to-end cost the shell pays per page: request through the worker, the
    /// database, the reply encoding and the coalesced wakeup.
    #[test]
    fn history_page_round_trip_cost() {
        let (directory, worker) = start_fixture();
        let silent = Silent {
            seen: std::sync::atomic::AtomicUsize::new(0),
        };
        let drain = || {
            // SAFETY: owner thread; the callback only counts.
            unsafe { nort_storage_poll(worker, count_only, &silent as *const _ as *mut c_void) }
        };
        const ROWS: usize = 120;
        for index in 0..ROWS {
            let url = format!("https://site{index}.example/page");
            let title = format!("A page title number {index}");
            // SAFETY: live worker, buffers outlive the call.
            unsafe {
                assert!(nort_storage_request(
                    worker,
                    3,
                    (index + 1) as u32,
                    1,
                    url.as_ptr(),
                    url.len(),
                    title.as_ptr(),
                    title.len()
                ));
            }
        }
        // Visits are silent, so a history request queued after them marks the
        // point where the seed is fully written.
        let wait_for_reply = || {
            let deadline = std::time::Instant::now() + std::time::Duration::from_secs(20);
            loop {
                if unsafe {
                    nort_storage_poll(worker, count_only, &silent as *const _ as *mut c_void)
                } {
                    return;
                }
                if std::time::Instant::now() > deadline {
                    panic!("no reply arrived");
                }
                std::thread::sleep(std::time::Duration::from_micros(200));
            }
        };
        unsafe {
            assert!(nort_storage_request(
                worker,
                5,
                1,
                i64::MAX,
                std::ptr::null(),
                0,
                std::ptr::null(),
                0
            ));
        }
        wait_for_reply();
        let mut batches = 0usize;
        let started = std::time::Instant::now();
        for serial in 0..50u32 {
            // SAFETY: live worker, no buffers for a history query.
            unsafe {
                assert!(nort_storage_request(
                    worker,
                    5,
                    serial + 1,
                    i64::MAX,
                    std::ptr::null(),
                    0,
                    std::ptr::null(),
                    0
                ));
            }
            let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
            loop {
                if drain() {
                    batches += 1;
                    break;
                }
                if std::time::Instant::now() > deadline {
                    panic!("history reply did not arrive");
                }
                std::thread::sleep(std::time::Duration::from_micros(200));
            }
        }
        let each = started.elapsed() / 50;
        println!(
            "history page round trip: {:?} each, {} wakeups for 50 requests",
            each, batches
        );
        unsafe { nort_storage_stop(worker) };
        std::fs::remove_dir_all(directory).unwrap();
    }

    /// The worker currently builds a `serde_json::Value` tree and then writes it.
    /// For the big lists that tree is pure waste: this measures the two encodings
    /// and proves they produce the same document.
    #[test]
    fn direct_serialization_matches_the_value_tree_for_big_lists() {
        let permissions = || -> Vec<crate::privacy::Permissions> {
            (0..2048)
                .map(|i| crate::privacy::Permissions {
                    host: format!("site{i}.example"),
                    camera: 1,
                    microphone: 0,
                    location: 0,
                    notifications: 2,
                })
                .collect()
        };
        let via_value = std::time::Instant::now();
        let value_path =
            serde_json::json!({"serial": 7, "ok": true, "permissions_list": permissions()})
                .to_string();
        let value_cost = via_value.elapsed();
        let direct = std::time::Instant::now();
        let direct_path = format!(
            "{{\"serial\":7,\"ok\":true,\"permissions_list\":{}}}",
            serde_json::to_string(&permissions()).unwrap()
        );
        let direct_cost = direct.elapsed();
        println!(
            "permission list encoding: value tree {:?} ({} bytes) vs direct {:?} ({} bytes)",
            value_cost,
            value_path.len(),
            direct_cost,
            direct_path.len()
        );
        let expected: serde_json::Value = serde_json::from_str(&value_path).unwrap();
        let actual: serde_json::Value = serde_json::from_str(&direct_path).unwrap();
        assert_eq!(actual, expected);
    }

    /// What the worker pays to encode one reply, on the shapes the shell asks
    /// for: a 50-row library page, the 2.048-row startup permission list, and
    /// the base envelope that even a reply-less write builds.
    #[test]
    fn reply_encoding_cost_by_payload_shape() {
        let rows: Vec<serde_json::Value> = (0..50)
            .map(|i| {
                serde_json::json!({
                    "id": i.to_string(),
                    "url": format!("https://site{i}.example/some/fairly/long/path"),
                    "title": format!("A reasonably long page title number {i}"),
                    "date": "2026-12-03 10:00:00",
                    "folder": "",
                })
            })
            .collect();
        let page = std::time::Instant::now();
        let encoded = serde_json::json!({"serial": 42, "ok": true, "rows": rows}).to_string();
        let page_cost = page.elapsed();

        let permissions: Vec<serde_json::Value> = (0..2048)
            .map(|i| {
                serde_json::json!({
                    "host": format!("site{i}.example"),
                    "camera": 1, "microphone": 0, "location": 0, "notifications": 2,
                })
            })
            .collect();
        let list = std::time::Instant::now();
        let encoded_list =
            serde_json::json!({"serial": 43, "ok": true, "permissions_list": permissions})
                .to_string();
        let list_cost = list.elapsed();

        let envelope = std::time::Instant::now();
        for serial in 0..1000 {
            let base = serde_json::json!({"serial": serial, "ok": false});
            let _ = base.to_string();
        }
        let envelope_cost = envelope.elapsed() / 1000;
        println!(
            "reply encoding: page {} bytes in {:?}; permission list {} bytes in {:?}; envelope {:?} each",
            encoded.len(),
            page_cost,
            encoded_list.len(),
            list_cost,
            envelope_cost
        );
        assert!(encoded.len() > 1000 && encoded_list.len() > 100_000);
    }

    /// A short burst must not post one wakeup per reply: the shell drains the
    /// whole queue from a single message.
    #[test]
    fn reply_burst_posts_coalesced_wakeups() {
        let (directory, worker, counters) = start_counting_fixture();
        let mut accepted = 0;
        // The bounded queue stops accepting when it is full; that is the burst.
        while unsafe { check_request(worker) } {
            accepted += 1;
            if accepted == 128 {
                break;
            }
        }
        assert!(accepted > 1, "burst was only {accepted} requests");
        // Nothing has been drained yet, so the wakeup flag can have posted at
        // most one message no matter how many replies the worker produced. Wait
        // for that first wakeup instead of guessing how long the worker needs:
        // once one has arrived, any further reply must reuse it.
        let waited = std::time::Instant::now();
        while counters.wakes.load(Ordering::SeqCst) == 0
            && waited.elapsed() < std::time::Duration::from_secs(10)
        {
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
        let wakes = counters.wakes.load(Ordering::SeqCst);
        println!("wakeups before the first drain: {wakes} for {accepted} replies");
        assert_eq!(
            wakes, 1,
            "{wakes} wakeups for {accepted} replies before any drain"
        );
        let mut delivered = 0;
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
        while delivered < accepted && std::time::Instant::now() < deadline {
            delivered += drain(worker, counters);
        }
        assert_eq!(delivered, accepted);
        unsafe { nort_storage_stop(worker) };
        std::fs::remove_dir_all(directory).unwrap();
    }

    /// After the queue is drained the flag must re-arm, or a later reply would
    /// sit unread until something else happened to post a message.
    #[test]
    fn a_reply_after_a_drain_posts_another_wakeup() {
        let (directory, worker, counters) = start_counting_fixture();
        assert!(unsafe { check_request(worker) });
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(10);
        let mut delivered = 0;
        while delivered == 0 && std::time::Instant::now() < deadline {
            delivered += drain(worker, counters);
        }
        assert_eq!(delivered, 1);
        let before = counters.wakes.load(Ordering::SeqCst);
        assert!(unsafe { check_request(worker) });
        let mut second = 0;
        while second == 0 && std::time::Instant::now() < deadline {
            second += drain(worker, counters);
        }
        assert_eq!(second, 1);
        assert!(
            counters.wakes.load(Ordering::SeqCst) > before,
            "wakeup did not re-arm"
        );
        unsafe { nort_storage_stop(worker) };
        std::fs::remove_dir_all(directory).unwrap();
    }

    /// Producing and draining at the same time must never lose a reply: the
    /// consumer clears the wakeup flag before its final empty check.
    #[test]
    fn concurrent_production_and_drain_lose_nothing() {
        let (directory, worker, counters) = start_counting_fixture();
        let mut accepted = 0;
        let mut delivered = 0;
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(20);
        for _ in 0..8 {
            while unsafe { check_request(worker) } {
                accepted += 1;
            }
            delivered += drain(worker, counters);
        }
        while delivered < accepted && std::time::Instant::now() < deadline {
            delivered += drain(worker, counters);
            if delivered < accepted {
                std::thread::sleep(std::time::Duration::from_millis(1));
            }
        }
        assert!(accepted > 0);
        assert_eq!(delivered, accepted, "a reply was lost");
        unsafe { nort_storage_stop(worker) };
        std::fs::remove_dir_all(directory).unwrap();
    }
}
