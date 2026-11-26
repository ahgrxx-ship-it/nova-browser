use nort_browser::browser::navigation::NavigationTarget;

mod downloads;
mod feather;
mod migration;
mod sessions;
mod storage;
mod storage_ffi;
mod urls;

/// Validates raw address-bar input before the CEF adapter interprets the URL.
///
/// # Safety
/// A non-null pointer must refer to `length` readable bytes for this call.
#[no_mangle]
pub unsafe extern "C" fn nort_navigation_input_valid(data: *const u8, length: usize) -> bool {
    if data.is_null() || length == 0 || length > 16 * 1024 {
        return false;
    }

    std::panic::catch_unwind(|| {
        // The caller keeps its UTF-8 string alive until this synchronous call returns.
        let bytes = unsafe { std::slice::from_raw_parts(data, length) };
        std::str::from_utf8(bytes).is_ok_and(|input| NavigationTarget::parse(input).is_ok())
    })
    .unwrap_or(false)
}

/// # Safety
/// The caller owns `length` readable bytes until the call returns.
#[no_mangle]
pub unsafe extern "C" fn nort_persistent_url_valid(data: *const u8, length: usize) -> bool {
    if data.is_null() || length == 0 || length > 8192 {
        return false;
    }
    std::panic::catch_unwind(|| {
        let bytes = unsafe { std::slice::from_raw_parts(data, length) };
        std::str::from_utf8(bytes).is_ok_and(urls::persistable)
    })
    .unwrap_or(false)
}
