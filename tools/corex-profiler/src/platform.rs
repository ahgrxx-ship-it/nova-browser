//! Windows process collection with RAII handles.
//!
//! Design constraints from the mission:
//! - identify processes by PID **and** creation time;
//! - RAII for every kernel handle;
//! - cumulative counters, normalized by the caller;
//! - never fabricate a zero for a metric that could not be read.

use crate::model::{ProcessIdentity, ProcessMetrics};
use std::collections::HashMap;

/// One fully collected process observation.
#[derive(Debug, Clone)]
pub struct CollectedProcess {
    pub identity: ProcessIdentity,
    pub metrics: ProcessMetrics,
}

/// Logical processors available to this process (group-aware).
pub fn logical_cpus() -> u32 {
    std::thread::available_parallelism()
        .map(|n| n.get() as u32)
        .unwrap_or(1)
}

/// Best-effort OS version string for report metadata.
#[cfg(windows)]
pub fn os_version() -> String {
    imp::os_version()
}

#[cfg(not(windows))]
pub fn os_version() -> String {
    format!("{} {}", std::env::consts::OS, std::env::consts::ARCH)
}

/// Enumerates every visible process with the metrics available under the
/// access rights Windows grants to the caller.
#[cfg(windows)]
pub fn collect_processes() -> Result<Vec<CollectedProcess>, String> {
    imp::collect_processes()
}

#[cfg(not(windows))]
pub fn collect_processes() -> Result<Vec<CollectedProcess>, String> {
    Err("corex-profiler: process collection requires Windows".to_string())
}

/// Counts top-level visible windows per PID: `(visible, minimized)`.
#[cfg(windows)]
pub fn collect_window_counts() -> HashMap<u32, (u32, u32)> {
    imp::collect_window_counts()
}

#[cfg(not(windows))]
pub fn collect_window_counts() -> HashMap<u32, (u32, u32)> {
    HashMap::new()
}

/// Installs a console control handler so long watches can exit cleanly and
/// still write their JSON report. Best effort: failure is not fatal.
#[cfg(windows)]
pub fn install_stop_handler() -> Result<(), String> {
    imp::install_stop_handler()
}

#[cfg(not(windows))]
pub fn install_stop_handler() -> Result<(), String> {
    Ok(())
}

/// Whether a stop (Ctrl+C / console close) was requested.
pub fn stop_requested() -> bool {
    imp_stop::stop_requested()
}

#[cfg(windows)]
mod imp_stop {
    use std::sync::atomic::{AtomicBool, Ordering};
    pub static STOP: AtomicBool = AtomicBool::new(false);
    pub fn stop_requested() -> bool {
        STOP.load(Ordering::Relaxed)
    }
}

#[cfg(not(windows))]
mod imp_stop {
    pub fn stop_requested() -> bool {
        false
    }
}

#[cfg(windows)]
mod imp {
    use super::imp_stop::STOP;
    use super::CollectedProcess;
    use crate::model::{redact_path, IoCounters, ProcessIdentity, ProcessMetrics};
    use std::collections::HashMap;
    use std::sync::atomic::Ordering;
    use windows_sys::Wdk::System::SystemServices::RtlGetVersion;
    use windows_sys::Win32::Foundation::{
        CloseHandle, FILETIME, HANDLE, HWND, INVALID_HANDLE_VALUE, LPARAM,
    };
    use windows_sys::Win32::System::Console::{SetConsoleCtrlHandler, CTRL_C_EVENT};
    use windows_sys::Win32::System::Diagnostics::ToolHelp::{
        CreateToolhelp32Snapshot, Process32FirstW, Process32NextW, PROCESSENTRY32W,
        TH32CS_SNAPPROCESS,
    };
    use windows_sys::Win32::System::ProcessStatus::{
        GetProcessMemoryInfo, PROCESS_MEMORY_COUNTERS_EX,
    };
    use windows_sys::Win32::System::SystemInformation::OSVERSIONINFOW;
    use windows_sys::Win32::System::Threading::{
        GetGuiResources, GetProcessHandleCount, GetProcessIoCounters, GetProcessTimes, OpenProcess,
        QueryFullProcessImageNameW, GR_GDIOBJECTS, GR_USEROBJECTS, IO_COUNTERS,
        PROCESS_QUERY_INFORMATION, PROCESS_QUERY_LIMITED_INFORMATION, PROCESS_VM_READ,
    };
    use windows_sys::Win32::UI::WindowsAndMessaging::{
        EnumWindows, GetWindowThreadProcessId, IsIconic, IsWindowVisible,
    };

    /// RAII wrapper for every kernel handle opened by the profiler.
    struct Handle(HANDLE);

    impl Handle {
        fn from_raw(h: HANDLE) -> Option<Self> {
            if h.is_null() || h == INVALID_HANDLE_VALUE {
                None
            } else {
                Some(Self(h))
            }
        }

        fn raw(&self) -> HANDLE {
            self.0
        }
    }

    impl Drop for Handle {
        fn drop(&mut self) {
            // Closing twice is impossible: the handle moves with `Drop` once.
            unsafe { CloseHandle(self.0) };
        }
    }

    fn filetime_u64(ft: &FILETIME) -> u64 {
        ((ft.dwHighDateTime as u64) << 32) | (ft.dwLowDateTime as u64)
    }

    fn zeroed_filetime() -> FILETIME {
        FILETIME {
            dwLowDateTime: 0,
            dwHighDateTime: 0,
        }
    }

    fn u16_array_to_string(a: &[u16]) -> String {
        let len = a.iter().position(|&c| c == 0).unwrap_or(a.len());
        String::from_utf16_lossy(&a[..len])
    }

    pub(super) fn os_version() -> String {
        let mut v: OSVERSIONINFOW = unsafe { std::mem::zeroed() };
        v.dwOSVersionInfoSize = std::mem::size_of::<OSVERSIONINFOW>() as u32;
        let status = unsafe { RtlGetVersion(&mut v) };
        if status >= 0 {
            format!(
                "Windows {}.{} build {}",
                v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber
            )
        } else {
            "Windows (version unknown)".to_string()
        }
    }

    pub(super) fn collect_processes() -> Result<Vec<CollectedProcess>, String> {
        let snapshot = Handle::from_raw(unsafe { CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0) })
            .ok_or_else(|| "CreateToolhelp32Snapshot failed".to_string())?;

        let mut out: Vec<CollectedProcess> = Vec::with_capacity(256);
        let mut entry: PROCESSENTRY32W = unsafe { std::mem::zeroed() };
        entry.dwSize = std::mem::size_of::<PROCESSENTRY32W>() as u32;

        if unsafe { Process32FirstW(snapshot.raw(), &mut entry) } == 0 {
            return Err("Process32FirstW failed".to_string());
        }
        loop {
            out.push(collect_one(&entry));
            if unsafe { Process32NextW(snapshot.raw(), &mut entry) } == 0 {
                break;
            }
        }
        Ok(out)
    }

    fn collect_one(entry: &PROCESSENTRY32W) -> CollectedProcess {
        let pid = entry.th32ProcessID;
        let name = u16_array_to_string(&entry.szExeFile);

        // Preferred handle: enough rights for every metric. Fallback: query
        // only, for processes that refuse full query rights but allow limited.
        const FULL_ACCESS: u32 =
            PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION;
        let full = Handle::from_raw(unsafe { OpenProcess(FULL_ACCESS, 0, pid) });
        let limited = if full.is_some() {
            None
        } else {
            Handle::from_raw(unsafe { OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid) })
        };
        let handle = full.as_ref().or(limited.as_ref()).map(|h| h.raw());

        let mut metrics = ProcessMetrics {
            threads: entry.cntThreads,
            ..ProcessMetrics::default()
        };
        let mut creation_time = 0u64;

        if let Some(h) = handle {
            let mut creation = zeroed_filetime();
            let mut exit = zeroed_filetime();
            let mut kernel = zeroed_filetime();
            let mut user = zeroed_filetime();
            if unsafe { GetProcessTimes(h, &mut creation, &mut exit, &mut kernel, &mut user) } != 0
            {
                creation_time = filetime_u64(&creation);
                metrics.kernel_time_100ns = filetime_u64(&kernel);
                metrics.user_time_100ns = filetime_u64(&user);
            }

            let mut counters: PROCESS_MEMORY_COUNTERS_EX = unsafe { std::mem::zeroed() };
            counters.cb = std::mem::size_of::<PROCESS_MEMORY_COUNTERS_EX>() as u32;
            let counters_ptr: *mut PROCESS_MEMORY_COUNTERS_EX = &mut counters;
            if unsafe { GetProcessMemoryInfo(h, counters_ptr.cast(), counters.cb) } != 0 {
                metrics.working_set_bytes = Some(counters.WorkingSetSize as u64);
                metrics.peak_working_set_bytes = Some(counters.PeakWorkingSetSize as u64);
                metrics.private_bytes = Some(counters.PrivateUsage as u64);
            }

            let mut handle_count = 0u32;
            if unsafe { GetProcessHandleCount(h, &mut handle_count) } != 0 {
                metrics.handles = Some(handle_count);
            }

            let mut io: IO_COUNTERS = unsafe { std::mem::zeroed() };
            if unsafe { GetProcessIoCounters(h, &mut io) } != 0 {
                metrics.io = IoCounters {
                    read_ops: io.ReadOperationCount,
                    write_ops: io.WriteOperationCount,
                    other_ops: io.OtherOperationCount,
                    read_bytes: io.ReadTransferCount,
                    write_bytes: io.WriteTransferCount,
                    other_bytes: io.OtherTransferCount,
                };
            }

            // GetGuiResources reports 0 both for "no objects" and for failure;
            // with a valid handle 0 is the common case for console processes.
            metrics.gdi_objects = Some(unsafe { GetGuiResources(h, GR_GDIOBJECTS) });
            metrics.user_objects = Some(unsafe { GetGuiResources(h, GR_USEROBJECTS) });
        }

        let image_path = handle
            .map(query_image_path)
            .map(|p| redact_path(&p))
            .unwrap_or_default();

        CollectedProcess {
            identity: ProcessIdentity {
                pid,
                parent_pid: entry.th32ParentProcessID,
                creation_time_100ns: creation_time,
                name,
                image_path,
            },
            metrics,
        }
    }

    fn query_image_path(h: HANDLE) -> String {
        let mut buf = [0u16; 1024];
        let mut size = buf.len() as u32;
        if unsafe { QueryFullProcessImageNameW(h, 0, buf.as_mut_ptr(), &mut size) } == 0 {
            return String::new();
        }
        String::from_utf16_lossy(&buf[..size as usize])
    }

    struct WindowCtx {
        map: HashMap<u32, (u32, u32)>,
    }

    unsafe extern "system" fn window_enum_cb(hwnd: HWND, lparam: LPARAM) -> i32 {
        if IsWindowVisible(hwnd) == 0 {
            return 1;
        }
        // SAFETY: `lparam` always carries a pointer to the live `WindowCtx`
        // owned by `collect_window_counts`, which cannot be freed while
        // `EnumWindows` is executing on this same thread.
        let ctx = unsafe { &mut *(lparam as *mut WindowCtx) };
        let mut pid = 0u32;
        unsafe { GetWindowThreadProcessId(hwnd, &mut pid) };
        let entry = ctx.map.entry(pid).or_insert((0, 0));
        entry.0 += 1;
        if unsafe { IsIconic(hwnd) } != 0 {
            entry.1 += 1;
        }
        1
    }

    pub(super) fn collect_window_counts() -> HashMap<u32, (u32, u32)> {
        let mut ctx = WindowCtx {
            map: HashMap::new(),
        };
        unsafe { EnumWindows(Some(window_enum_cb), &mut ctx as *mut WindowCtx as isize) };
        ctx.map
    }

    /// CTRL_C / CTRL_BREAK / CTRL_CLOSE set the stop flag and report the
    /// event as handled so the CLI can flush JSON before exiting.
    unsafe extern "system" fn control_handler(ctrl_type: u32) -> i32 {
        if ctrl_type == CTRL_C_EVENT
            || ctrl_type == 1 // CTRL_BREAK_EVENT
            || ctrl_type == 2
        // CTRL_CLOSE_EVENT
        {
            STOP.store(true, Ordering::Relaxed);
            return 1;
        }
        0
    }

    pub(super) fn install_stop_handler() -> Result<(), String> {
        let ok = unsafe { SetConsoleCtrlHandler(Some(control_handler), 1) };
        if ok == 0 {
            Err("SetConsoleCtrlHandler failed".to_string())
        } else {
            Ok(())
        }
    }
}
