#![deny(unsafe_op_in_unsafe_fn)]

use std::{
    collections::HashMap,
    ffi::c_void,
    panic::{catch_unwind, AssertUnwindSafe},
    path::PathBuf,
    sync::{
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

pub struct Worker {
    commands: Arc<crate::scheduler::Scheduler<Request>>,
    replies: Receiver<String>,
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
                                .map(|rows| reply["rows"] = serde_json::json!(rows)),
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
                                        crate::sessions::save(&mut store.0, &session)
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
                                .map(|rows| reply["sites"] = serde_json::json!(rows)),
                            PrivacyClear => {
                                { crate::privacy::clear_site(&mut store.0, &request.url) }
                                    .map(|removed| reply["removed"] = removed.into())
                            }
                            PrivacyList => crate::privacy::all(&store.0)
                                .map(|rows| reply["permissions_list"] = serde_json::json!(rows)),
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
                            reply["ok"] = true.into();
                        }
                    }
                    if responses.send(reply.to_string()).is_ok() {
                        notify(context);
                    }
                }
            })?;
        Ok(Self {
            commands,
            replies,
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
#[no_mangle]
pub unsafe extern "C" fn nort_storage_poll(
    worker: *mut Worker,
    read: ReadReply,
    context: *mut c_void,
) -> bool {
    catch_unwind(AssertUnwindSafe(|| {
        let reply = {
            let registry = registry().lock().unwrap_or_else(|e| e.into_inner());
            let Some(entry) = registry.workers.get(&(worker as usize)) else {
                return false;
            };
            if entry.owner != thread::current().id() {
                return false;
            }
            let Ok(reply) = entry.worker.replies.try_recv() else {
                return false;
            };
            entry.worker.commands.complete();
            reply
        };
        read(context, reply.as_ptr(), reply.len());
        true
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
}
