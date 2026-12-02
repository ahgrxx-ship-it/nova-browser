use nort_browser::browser::navigation::NavigationTarget;

pub mod credentials;

pub mod active_cpu_bench;

mod downloads;
mod feather;
mod liquid;
mod maintenance;
mod migration;
mod privacy;
mod recovery;
mod scheduler;
mod sessions;
mod storage;
mod storage_ffi;
mod urls;

/// Resolve native address-bar input into an owned URL copied to the caller.
/// No allocation crosses the ABI and insufficient output space writes nothing.
///
/// # Safety
/// `data` owns `length` readable bytes and `output` owns `capacity` writable bytes
/// for this call. The regions must not overlap.
#[no_mangle]
pub unsafe extern "C" fn nort_omnibox_resolve(
    data: *const u8,
    length: usize,
    google: bool,
    output: *mut u8,
    capacity: usize,
) -> usize {
    if data.is_null()
        || output.is_null()
        || length == 0
        || length > 16 * 1024
        || capacity > 64 * 1024
        || (data as usize).checked_add(length).is_none()
        || (output as usize).checked_add(capacity).is_none()
    {
        return 0;
    }
    let input_start = data as usize;
    let output_start = output as usize;
    if input_start < output_start + capacity && output_start < input_start + length {
        return 0;
    }
    std::panic::catch_unwind(|| {
        // SAFETY: caller provides a readable allocation; bounds and disjointness
        // are checked above. The borrowed input never outlives this call.
        let bytes = unsafe { std::slice::from_raw_parts(data, length) };
        let Ok(input) = std::str::from_utf8(bytes) else {
            return 0;
        };
        let Ok(url) = nort_browser::browser::omnibox::resolve(input, google) else {
            return 0;
        };
        if url.len() > capacity {
            return 0;
        }
        // SAFETY: caller owns capacity writable bytes, the output fits, and its
        // range is disjoint from the borrowed input and Rust-owned URL.
        unsafe {
            std::ptr::copy_nonoverlapping(url.as_ptr(), output, url.len());
        }
        url.len()
    })
    .unwrap_or(0)
}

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

#[cfg(test)]
mod omnibox_ffi_tests {
    use super::*;

    #[test]
    fn rejects_overlapping_ranges_without_touching_input() {
        let mut bytes = *b"example.com.....................................................";
        let before = bytes;
        let result = unsafe {
            nort_omnibox_resolve(bytes.as_ptr(), 11, true, bytes.as_mut_ptr(), bytes.len())
        };
        assert_eq!(result, 0);
        assert_eq!(bytes, before);
    }
    #[test]
    fn copies_a_complete_query_and_does_not_partially_write() {
        let input = b"chrome extensions";
        let mut output = [0xa5; 128];
        let n = unsafe {
            nort_omnibox_resolve(
                input.as_ptr(),
                input.len(),
                true,
                output.as_mut_ptr(),
                output.len(),
            )
        };
        assert_eq!(
            &output[..n],
            b"https://www.google.com/search?q=chrome%20extensions"
        );
        assert_eq!(output[n], 0xa5);
        let mut small = [0xa5; 4];
        assert_eq!(
            unsafe {
                nort_omnibox_resolve(
                    input.as_ptr(),
                    input.len(),
                    true,
                    small.as_mut_ptr(),
                    small.len(),
                )
            },
            0
        );
        assert_eq!(small, [0xa5; 4]);
        for invalid in [b"\xff".as_slice(), b"javascript:alert(1)", b"a\n"] {
            assert_eq!(
                unsafe {
                    nort_omnibox_resolve(
                        invalid.as_ptr(),
                        invalid.len(),
                        true,
                        output.as_mut_ptr(),
                        output.len(),
                    )
                },
                0
            );
        }
        assert_eq!(
            unsafe {
                nort_omnibox_resolve(std::ptr::null(), 1, true, output.as_mut_ptr(), output.len())
            },
            0
        );
    }
}
