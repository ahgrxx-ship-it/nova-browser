use std::{
    ffi::c_void,
    panic::{catch_unwind, AssertUnwindSafe},
    path::PathBuf,
    sync::mpsc::{self, Receiver, SyncSender},
    thread::{self, JoinHandle},
};

use crate::storage::{safe_title, web_address, Store};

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
    commands: Option<SyncSender<Request>>,
    replies: Receiver<String>,
    thread: Option<JoinHandle<()>>,
}

impl Worker {
    fn start(directory: PathBuf, notify: Notify, context: usize) -> std::io::Result<Self> {
        let (commands, requests) = mpsc::sync_channel::<Request>(32);
        let (responses, replies) = mpsc::channel();
        let thread = thread::Builder::new()
            .name("nort-storage".into())
            .spawn(move || {
                let mut database = Store::open(&directory);
                let mut pending = None;
                let mut transfers = crate::downloads::Transfers::default();
                while let Ok(request) = requests.recv() {
                    if database.is_err() {
                        database = Store::open(&directory);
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
                        };
                        if outcome.is_ok() {
                            if matches!(request.operation, Visit | SaveSession) {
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
            commands: Some(commands),
            replies,
            thread: Some(thread),
        })
    }
}

impl Drop for Worker {
    fn drop(&mut self) {
        self.commands.take();
        if let Some(thread) = self.thread.take() {
            let _ = thread.join();
        }
    }
}

/// The path must point to `length` readable UTF-16 code units. The callback may run on the
/// worker thread and must remain callable until stop returns. Context is an opaque value.
#[no_mangle]
pub unsafe extern "C" fn nort_storage_start(
    path: *const u16,
    length: usize,
    notify: Notify,
    context: usize,
) -> *mut Worker {
    catch_unwind(|| {
        if path.is_null() || length == 0 || length > 32767 {
            return std::ptr::null_mut();
        }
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
            .map(|worker| Box::into_raw(Box::new(worker)))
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
        let Some((worker, operation)) =
            (unsafe { worker.as_ref() }).zip(Operation::parse(operation))
        else {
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
        if serial == 0 || key <= 0 || url_len > url_limit || title_len > 4096 {
            return false;
        }
        let as_text = |ptr, len| {
            if len == 0 {
                return Some("");
            }
            if (ptr as *const u8).is_null() {
                return None;
            }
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
        worker.commands.as_ref().is_some_and(|commands| {
            commands
                .try_send(Request {
                    operation,
                    serial,
                    key,
                    url: url.into(),
                    title: safe_title(title),
                })
                .is_ok()
        })
    }))
    .unwrap_or(false)
}

/// A reply slice is valid only inside this synchronous callback. The callback
/// must not stop the worker or unwind across the boundary.
#[no_mangle]
pub unsafe extern "C" fn nort_storage_poll(
    worker: *mut Worker,
    read: ReadReply,
    context: *mut c_void,
) -> bool {
    catch_unwind(AssertUnwindSafe(|| {
        let Some(worker) = (unsafe { worker.as_ref() }) else {
            return false;
        };
        let Ok(reply) = worker.replies.try_recv() else {
            return false;
        };
        read(context, reply.as_ptr(), reply.len());
        true
    }))
    .unwrap_or(false)
}

/// The UI owner stops this worker once, after it has stopped sending requests.
#[no_mangle]
pub unsafe extern "C" fn nort_storage_stop(worker: *mut Worker) {
    if !worker.is_null() {
        let _ = catch_unwind(AssertUnwindSafe(|| drop(unsafe { Box::from_raw(worker) })));
    }
}
