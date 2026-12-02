//! Synthetic-only DPAPI boundary. No capture, autofill or page-facing API.
//! DPAPI protects at rest for the Windows user, not against other processes
//! running as that user. Callers must obtain profile/origin from trusted CEF
//! state. Context binding prevents accidental cross-origin/profile use, not a
//! malicious same-user process which can choose that same context.
#![deny(unsafe_op_in_unsafe_fn)]

const MAX_SECRET: usize = 64 * 1024;
const MAX_ENVELOPE: usize = 128 * 1024;

#[derive(Debug, PartialEq, Eq)]
pub enum Error {
    InvalidInput,
    Platform,
}

pub struct ProfileId(String);
impl ProfileId {
    pub fn parse(value: &str) -> Result<Self, Error> {
        if value.is_empty()
            || value.len() > 64
            || !value
                .bytes()
                .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'-')
        {
            return Err(Error::InvalidInput);
        }
        Ok(Self(value.to_owned()))
    }

    pub fn as_str(&self) -> &str {
        &self.0
    }
}

/// A conservative ASCII HTTPS origin accepted from trusted browser state.
/// Unicode hosts must already be canonicalized to ASCII by Chromium.
pub struct CanonicalOrigin(String);
impl CanonicalOrigin {
    pub fn parse(value: &str) -> Result<Self, Error> {
        let authority = value.strip_prefix("https://").ok_or(Error::InvalidInput)?;
        if authority.is_empty()
            || authority.len() > 253
            || !authority.is_ascii()
            || authority
                .bytes()
                .any(|c| c.is_ascii_control() || c.is_ascii_whitespace() || b"/@?#\\%".contains(&c))
        {
            return Err(Error::InvalidInput);
        }
        let (host, port) = if let Some(tail) = authority.strip_prefix('[') {
            let (host, tail) = tail.split_once(']').ok_or(Error::InvalidInput)?;
            let address: std::net::Ipv6Addr = host.parse().map_err(|_| Error::InvalidInput)?;
            let port = if tail.is_empty() {
                None
            } else {
                Some(tail.strip_prefix(':').ok_or(Error::InvalidInput)?)
            };
            (format!("[{address}]"), port)
        } else {
            let (host, port) = authority
                .split_once(':')
                .map_or((authority, None), |(h, p)| (h, Some(p)));
            if !host.split('.').all(|label| {
                !label.is_empty()
                    && label.len() <= 63
                    && !label.starts_with('-')
                    && !label.ends_with('-')
                    && label
                        .bytes()
                        .all(|c| c.is_ascii_alphanumeric() || c == b'-')
            }) {
                return Err(Error::InvalidInput);
            }
            // Chromium must resolve ambiguous numeric host spellings first.
            // Accept only canonical dotted-decimal IPv4 at this boundary.
            if host.bytes().all(|c| c.is_ascii_digit() || c == b'.')
                && host.parse::<std::net::Ipv4Addr>().is_err()
            {
                return Err(Error::InvalidInput);
            }
            (host.to_ascii_lowercase(), port)
        };
        let port = match port {
            None => 443,
            Some(p) if !p.is_empty() && p.bytes().all(|c| c.is_ascii_digit()) => {
                p.parse::<u16>().map_err(|_| Error::InvalidInput)?
            }
            _ => return Err(Error::InvalidInput),
        };
        if port == 0 {
            return Err(Error::InvalidInput);
        }
        Ok(Self(if port == 443 {
            format!("https://{host}")
        } else {
            format!("https://{host}:{port}")
        }))
    }

    pub fn as_str(&self) -> &str {
        &self.0
    }
}

/// Owned secret, intentionally without Debug, Display, Clone or serialization.
/// Wiping this allocation does not erase copies held by the caller or Windows.
pub struct SecretBytes(Vec<u8>);
impl SecretBytes {
    pub fn from_owned(bytes: Vec<u8>) -> Result<Self, Error> {
        let secret = Self(bytes);
        if secret.0.is_empty() || secret.0.len() > MAX_SECRET {
            return Err(Error::InvalidInput);
        }
        Ok(secret)
    }
    pub fn expose(&self) -> &[u8] {
        &self.0
    }
}
fn wipe(bytes: &mut [u8]) {
    for byte in bytes {
        // SAFETY: each reference points to one live, exclusively borrowed byte.
        unsafe { std::ptr::write_volatile(byte, 0) };
    }
    std::sync::atomic::compiler_fence(std::sync::atomic::Ordering::SeqCst);
}
impl Drop for SecretBytes {
    fn drop(&mut self) {
        wipe(&mut self.0);
    }
}
pub struct EncryptedCredential(Vec<u8>);
impl EncryptedCredential {
    pub fn from_owned(bytes: Vec<u8>) -> Result<Self, Error> {
        if bytes.is_empty() || bytes.len() > MAX_ENVELOPE {
            return Err(Error::InvalidInput);
        }
        Ok(Self(bytes))
    }
    pub fn ciphertext(&self) -> &[u8] {
        &self.0
    }
}

#[cfg(windows)]
mod windows {
    use super::*;
    use std::{ffi::c_void, ptr};
    #[repr(C)]
    struct Blob {
        size: u32,
        data: *mut u8,
    }
    #[link(name = "crypt32")]
    extern "system" {
        fn CryptProtectData(
            input: *const Blob,
            description: *const u16,
            entropy: *const Blob,
            reserved: *mut c_void,
            prompt: *mut c_void,
            flags: u32,
            output: *mut Blob,
        ) -> i32;
        fn CryptUnprotectData(
            input: *const Blob,
            description: *mut *mut u16,
            entropy: *const Blob,
            reserved: *mut c_void,
            prompt: *mut c_void,
            flags: u32,
            output: *mut Blob,
        ) -> i32;
    }
    #[link(name = "kernel32")]
    extern "system" {
        fn LocalFree(memory: *mut c_void) -> *mut c_void;
    }
    struct LocalBlob(Blob);
    impl Drop for LocalBlob {
        fn drop(&mut self) {
            if !self.0.data.is_null() {
                // SAFETY: successful DPAPI calls return this LocalAlloc-owned
                // allocation and its byte length. It is wiped before LocalFree.
                unsafe {
                    wipe(std::slice::from_raw_parts_mut(
                        self.0.data,
                        self.0.size as usize,
                    ));
                    LocalFree(self.0.data.cast());
                }
            }
        }
    }
    fn transform(
        protect: bool,
        profile: &ProfileId,
        origin: &CanonicalOrigin,
        bytes: &[u8],
    ) -> Result<Vec<u8>, Error> {
        let context = format!(
            "NORT Rust synthetic credential v1\n{}\n{}",
            profile.0, origin.0
        );
        let input = Blob {
            size: bytes.len() as u32,
            data: bytes.as_ptr().cast_mut(),
        };
        let entropy = Blob {
            size: context.len() as u32,
            data: context.as_ptr().cast_mut(),
        };
        let mut output = LocalBlob(Blob {
            size: 0,
            data: ptr::null_mut(),
        });
        // SAFETY: input and entropy are bounded, live byte slices for the entire
        // synchronous call. Windows only reads them. Output is exclusively owned
        // by LocalBlob, and no UI prompt or machine-wide protection is requested.
        let ok = unsafe {
            if protect {
                CryptProtectData(
                    &input,
                    ptr::null(),
                    &entropy,
                    ptr::null_mut(),
                    ptr::null_mut(),
                    1,
                    &mut output.0,
                )
            } else {
                CryptUnprotectData(
                    &input,
                    ptr::null_mut(),
                    &entropy,
                    ptr::null_mut(),
                    ptr::null_mut(),
                    1,
                    &mut output.0,
                )
            }
        };
        if ok == 0 {
            return Err(Error::Platform);
        }
        let limit = if protect { MAX_ENVELOPE } else { MAX_SECRET };
        if output.0.data.is_null() || output.0.size == 0 || output.0.size as usize > limit {
            return Err(Error::Platform);
        }
        // SAFETY: successful DPAPI result has the checked length and remains
        // alive until LocalBlob drops. The copied allocation has Rust ownership.
        Ok(unsafe { std::slice::from_raw_parts(output.0.data, output.0.size as usize) }.to_vec())
    }
    pub fn protect_synthetic(
        profile: &ProfileId,
        origin: &CanonicalOrigin,
        secret: &SecretBytes,
    ) -> Result<EncryptedCredential, Error> {
        Ok(EncryptedCredential(transform(
            true,
            profile,
            origin,
            secret.expose(),
        )?))
    }
    pub fn unprotect_synthetic(
        profile: &ProfileId,
        origin: &CanonicalOrigin,
        encrypted: &EncryptedCredential,
    ) -> Result<SecretBytes, Error> {
        SecretBytes::from_owned(transform(false, profile, origin, encrypted.ciphertext())?)
    }
}
#[cfg(windows)]
pub use windows::{protect_synthetic, unprotect_synthetic};

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn rejects_non_origin_and_unsafe_profile_inputs() {
        for value in [
            "http://example.com",
            "https://user:pass@example.com",
            "https://example.com/",
            "https://example.com?q=x",
            "https://example.com:0",
            "https://example.com:65536",
            "https://[::1]junk",
            "https://127.000.0.1",
            "https://999.1.1.1",
        ] {
            assert!(CanonicalOrigin::parse(value).is_err());
        }
        assert!(ProfileId::parse("../other").is_err());
        assert_eq!(
            CanonicalOrigin::parse("https://EXAMPLE.com:443").unwrap().0,
            "https://example.com"
        );
        assert_eq!(
            CanonicalOrigin::parse("https://[::1]:8443").unwrap().0,
            "https://[::1]:8443"
        );
    }
    #[cfg(windows)]
    #[test]
    fn dpapi_synthetic_origin_profile_and_tamper_checks() {
        let profile = ProfileId::parse("default").unwrap();
        let origin = CanonicalOrigin::parse("https://example.com").unwrap();
        let secret = SecretBytes::from_owned(b"synthetic-only".to_vec()).unwrap();
        let mut envelope = protect_synthetic(&profile, &origin, &secret).unwrap();
        assert_ne!(envelope.ciphertext(), secret.expose());
        assert_eq!(
            unprotect_synthetic(&profile, &origin, &envelope)
                .unwrap()
                .expose(),
            secret.expose()
        );
        assert!(
            unprotect_synthetic(&ProfileId::parse("other").unwrap(), &origin, &envelope).is_err()
        );
        assert!(unprotect_synthetic(
            &profile,
            &CanonicalOrigin::parse("https://other.example").unwrap(),
            &envelope
        )
        .is_err());
        envelope.0[20] ^= 1;
        assert!(unprotect_synthetic(&profile, &origin, &envelope).is_err());
    }
}
