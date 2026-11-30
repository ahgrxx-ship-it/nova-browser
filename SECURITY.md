# Security Policy

**Status:** Private experimental CEF Preview. Production security review and Beta gates remain open. Mission 001 requirements are preserved below.
**Date:** 2026-11-30
**Related:** [ARCHITECTURE.md](ARCHITECTURE.md), [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md), [ROADMAP.md](ROADMAP.md).

## 1. Current status

NORT now integrates CEF, a native shell, profile storage, downloads and private unsigned installers. It is not a security-audited production browser. Password management, general extension support, Sync and automatic remote updates are not enabled. The requirements below remain release gates; a working build does not prove their completion.

M014 adds offline Rust address/search routing and local suggestions over a bounded recent database window. Input is length checked; credentials, unsafe protocols and implicit file paths are rejected by navigation routing, followed by CEF validation. The suggestion operation is native-only and exposes no web bridge. SQLite queries use bound parameters on the existing worker. Typed queries are not sent to an autocomplete service or stored by the suggestion operation.

Developer tracing requires explicit opt-in, isolated test storage and a temporary engine profile. It writes to a new exclusive GUID directory and is off in normal use. Raw traces may contain sensitive metadata: use synthetic data, keep them local and review before sharing. Only audited summaries are tracked. Security configuration remains unchanged; recent Windows CI verified HTTPS/AppContainer but failed persistent startup, so it does not qualify as a fully passing release gate.

The security requirements below are **release-blocking** for any future build that claims to be a browser. They are written now so that engine and UI decisions are evaluated against them rather than retrofitted later.

## 2. Threat model

A browser is a security boundary between untrusted web content and the user's data, operating system, and other applications. NORT's threat model includes:

| Threat | Examples | Primary controls |
|---|---|---|
| **Renderer compromise** | A malicious page exploits the rendering engine and attempts to read other sites or the OS. | Chromium sandbox, Site Isolation, least privilege, prompt security updates. |
| **Cross-site data access** | A page reads another origin's DOM, cookies, or process memory. | Site Isolation, same-origin policy, process-model verification. |
| **Malicious downloads** | A downloaded file exploits the OS or tricks the user into running it. | Download warnings, Mark-of-the-Web where applicable, no auto-execution, safe defaults. |
| **Malicious extensions** | An extension reads all pages, injects scripts, or exfiltrates data. | Explicit permissions, controlled install sources, extension sandboxing, removal path. |
| **IPC/command injection** | Web content or a compromised renderer sends malformed messages to the browser process. | Validate at the boundary, typed messages, no shell execution, fuzzing. |
| **Profile theft** | Another local process reads cookies, history, tokens, or session data. | OS user-bound protection, profile permissions, no plaintext secrets, encryption where available. |
| **Update-channel compromise** | A malicious update installs code. | Signed manifests, signature verification, HTTPS, rollback protection. |
| **Supply-chain compromise** | A dependency or build tool is compromised. | Pinned dependencies, lockfiles, SBOM, provenance, review, least-privilege CI. |
| **Privacy leakage** | Telemetry, crash reports, or vendor services send browsing data. | No undisclosed telemetry, network-call audit, opt-in reports, scrubbing. |
| **UI spoofing** | A page draws a fake address bar or permission prompt. | Native shell chrome, clear permission UI, no page-controlled security indicators. |
| **Denial of service** | A page or extension exhausts memory/CPU and makes the browser unusable. | Process isolation, tab lifecycle policy, rate limits, safe recovery. |
| **Session corruption** | A crash or malicious local write destroys the session. | Atomic journal writes, backup snapshot, schema validation, no secrets in journal. |

## 3. Non-negotiable principles

1. **Do not disable Chromium sandboxing or Site Isolation to improve performance, compatibility, or benchmark scores.**
2. **Never store passwords, tokens, or other secrets in plaintext.**
3. **Do not implement cryptographic primitives or a password manager from scratch.** Use established OS/engine facilities or reviewed libraries.
4. **Treat web content, downloads, extensions, IPC messages, command-line arguments, and profile files as untrusted.**
5. **Keep browser profiles separate from the source tree and out of version control.**
6. **Do not collect telemetry by default without clear disclosure and explicit consent.**
7. **Do not ship with remote debugging, automation endpoints, or developer ports enabled by default.**
8. **Do not silently install extensions or enable extension permissions.**
9. **Do not execute shell commands or arbitrary binaries from web content.**
10. **Do not put URLs, page contents, form values, passwords, or tokens in logs or crash reports.**
11. **Sign release binaries and updates; fail closed if verification fails.**
12. **Establish a Chromium/CEF security-update process before public distribution.**

## 4. Engine security requirements

### 4.1 Sandbox

- Renderer, GPU, and utility processes run with Chromium's sandbox.
- No `--no-sandbox` flag, unsandboxed fallback, or "performance mode" that disables the sandbox.
- The browser process runs at the normal user privilege level, not elevated.
- The Windows sandbox helper/subprocess configuration is verified in the engine spike.
- A release test confirms no unsandboxed renderer is created.

### 4.2 Site Isolation

- Site Isolation is enabled and verified with a controlled cross-site process test.
- A flag check alone is not sufficient evidence.
- Any engine patch that affects process isolation requires a security review.
- Cross-origin frames, popups, and workers are covered by the test.

### 4.3 IPC and boundary validation

- The Rust/C++ boundary uses a narrow, versioned contract.
- No Rust panics cross the FFI boundary.
- Messages are length-checked, type-checked, and rejected on invalid input.
- No string interpolation into shell commands, file paths, or URLs without validation.
- Fuzz the URL parser, session journal, configuration parser, and IPC decoder.

### 4.4 Permissions

- Camera, microphone, screen sharing, notifications, geolocation, USB/Bluetooth, clipboard, and downloads use explicit prompts.
- Defaults are deny or ask, never silent allow.
- Permission state is visible and revocable per site.
- A page cannot draw a native-looking permission prompt.

### 4.5 Downloads

- Downloads are treated as untrusted files.
- The browser does not auto-execute downloaded files.
- Mark-of-the-Web is applied where the platform supports it.
- File names and paths are validated; path traversal is rejected.
- Download state survives a browser restart where the engine supports it.

### 4.6 Extensions

The extension target is a Phase 1 decision. Until it is approved:

- No extension support is promised.
- No silent sideloading.
- Extensions cannot disable sandboxing or Site Isolation.
- Extension permissions are displayed and reviewed.
- A disabled or removed extension cannot leave the browser in a broken state.
- The extension API surface is part of the security review.

### 4.7 Remote debugging and automation

- Remote debugging is disabled in release builds.
- Automation endpoints are not exposed to web content.
- Developer builds that enable debugging must be clearly labeled and must not use a production profile.

## 5. Data protection

### 5.1 Profile data

- Profiles live outside the installation directory and the source tree.
- Profile files use OS user-bound permissions.
- Cookies, tokens, and credentials use engine/OS protection where available.
- NORT does not duplicate secrets into its own logs or session journal.
- Uninstall asks whether to keep or delete profile data.

### 5.2 Secrets

- No plaintext passwords or tokens in source, config, logs, crash reports, or test fixtures.
- Secret scanning is part of the release checklist.
- Test canaries are used to verify scrubbing.
- Signing keys are stored in a hardware-backed or otherwise protected store, not in the repository.

### 5.3 Logs and diagnostics

- Logs are local by default.
- URLs, page contents, form values, and headers are redacted or excluded.
- Diagnostic bundles are user-exported and reviewed before sharing.
- Crash reporting is opt-in and scrubbed.

## 6. Privacy and network behavior

- A fresh install makes no analytics or telemetry request.
- Every non-page network call (updates, safe browsing, variations, crash reporting, sync, vendor services) is documented.
- Nonessential calls are disabled by default.
- A packet capture of a fresh install and a normal browsing session is reviewed before beta.
- The UI explains what leaves the device and how to disable it.
- No browsing history or page content is sent to a NORT-operated service without explicit consent.

See PRIV-001 through PRIV-005 in [PRODUCT_REQUIREMENTS.md](PRODUCT_REQUIREMENTS.md).

## 7. Security updates

### 7.1 Upstream cadence

Chrome moved to a two-week stable release cycle starting with Chrome 153 in September 2026; Extended Stable remains on an eight-week cadence. Chromium security fixes can land at any time. CEF releases track Chromium milestones but may lag.

NORT must maintain:

- A pinned CEF/Chromium version and build manifest.
- A process for monitoring Chromium and CEF security advisories.
- A severity matrix and response targets approved before public alpha.
- A rebuild/test/release runbook for critical vulnerabilities.
- A source-build or emergency-patch path if a binary CEF release is not timely.
- A signed update channel and rollback procedure.

### 7.2 Provisional response requirements

Exact timelines are not commitments until staffing and the update pipeline are proven. Before beta, the project must document:

- Who owns security triage.
- How advisories are received.
- How a critical fix is validated and shipped.
- How users are notified.
- How a bad update is rolled back.

A browser without a credible update path must not be distributed publicly.

## 8. Supply chain and build security

- Commit the dependency lockfile.
- Remove unused dependencies.
- Review new dependencies for necessity, license, maintenance, and attack surface.
- Generate an SBOM for release builds.
- Record build provenance and toolchain versions.
- Use least-privilege CI credentials.
- Do not store signing keys in CI logs or artifacts.
- Verify downloaded CEF/Chromium artifacts and pin versions.
- Reproducible builds are a goal; if full reproducibility is not achievable, document the gap.

## 9. Vulnerability reporting

Before public alpha, NORT must publish:

- A private security-reporting contact or form.
- A statement that exploit details should not be posted publicly.
- A process for acknowledgement, triage, fix, and disclosure.
- A credit policy for reporters.

Do not publish exploit details in public issue reports.

## 10. Security testing and release checklist

### 10.1 Testing

- Threat model review for each phase.
- Code review for all FFI/unsafe code.
- Fuzzing for parsers and IPC.
- Sandbox and Site Isolation regression tests.
- Permission and download tests.
- Canary-secret tests for logs and crash reports.
- Network-call capture.
- Dependency and secret scans.
- External penetration test before public beta, if resources allow.

### 10.2 Release checklist

- [ ] Sandbox enabled and verified.
- [ ] Site Isolation enabled and verified.
- [ ] No remote debugging or automation endpoint in release.
- [ ] Permissions default to deny/ask.
- [ ] Downloads treated as untrusted.
- [ ] Extension target and permissions reviewed.
- [ ] Fresh-install network capture matches the documented list.
- [ ] Crash reports scrubbed and opt-in.
- [ ] No secrets in logs, fixtures, or artifacts.
- [ ] Dependency lockfile and SBOM present.
- [ ] Binaries and update manifests signed.
- [ ] Update and rollback drill passed.
- [ ] Vulnerability-reporting channel published.
- [ ] Security notes and known issues written.

## 11. Incident response

Before beta, define:

1. How a vulnerability or compromised update is detected.
2. Who can declare an incident.
3. How the affected versions are identified.
4. How a fix is built, tested, signed, and shipped.
5. How users are notified without disclosing exploit details prematurely.
6. How the incident is reviewed and documented afterward.

## 12. Open security decisions

1. CEF version and update model.
2. Whether NORT will maintain a source-build/emergency-patch capability.
3. Extension compatibility target and install policy.
4. DRM/codec licensing and component-update model.
5. Signing-key storage and release access control.
6. Vulnerability-reporting contact and response targets.
7. Crash-reporting backend and scrubbing implementation.
8. Third-party security review timing.
9. Profile encryption model on Windows.
10. Whether a bug bounty is appropriate after public beta.

## 13. Mission 014 release gates · 29 November 2026

This remains a private Preview checkpoint. A passing Rust suite or a generated
installer does not establish Beta readiness. See KNOWN-ISSUES.md and the complete
BETA-MASTER-PLAN.md acceptance criteria.

- The pinned CEF 156.0.30 / Chromium 156.0.8078.96 has not been certified as the
  latest security-patched distribution for this release. Attempts to verify the
  current upstream listings were unavailable through the research tool. Check the
  [official CEF build index](https://cef-builds.spotifycdn.com/index.html) and
  [Chrome security releases](https://chromereleases.googleblog.com/) before delivery;
  do not infer security support from a milestone number alone.
- Preserve renderer sandbox, Site Isolation, network AppContainer, TLS checks and
  profile separation. Recheck the actual delivered executable, not just its flags.
- Manual tab unload remains one-shot and conservative. Unknown activity is never
  automatically discarded; beforeunload is an additional veto, not proof that all
  work is recoverable. No generic privileged web/native bridge is introduced.
- The optional test navigation diagnostic contains scalar stages/readiness flags
  in a window property, only with NORT_TEST_STORAGE_ROOT set. It records no URL,
  credentials or page data; the application never reads it to authorize an action.
- Password storage, personal autofill, extensions and Sync remain unavailable
  until their individual security reviews pass. Tests must use synthetic data.
- Existing packages are unsigned. SHA256SUMS verifies integrity, not distributor
  identity. Remote automatic updates stay disabled until authenticated manifests,
  trusted signatures, rollback protection and recovery are implemented. Private
  manual updates remain the current delivery method; no certificate is purchased.
- Artifact storage quota currently blocks new downloadable packages. Preserve old
  releases and do not enable billing or delete artifacts to conceal that blocker.
