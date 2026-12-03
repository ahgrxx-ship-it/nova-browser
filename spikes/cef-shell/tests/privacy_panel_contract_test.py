"""Static contract for the privacy panel that cannot be compiled off Windows.

Checks that every id used by the C++ panel is declared exactly once, that the
dialog resource only uses declared ids, and that every backend operation the
panel relies on exists in the FFI table.
"""

import pathlib
import re
import sys

OPS = {
    "PrivacyGet": 21,
    "PrivacySet": 22,
    "PrivacyInventory": 23,
    "PrivacyClear": 24,
    "Backup": 25,
    "MaintenanceStats": 26,
    "MaintenancePrune": 27,
    "MaintenanceCompact": 28,
    "ZoomGet": 29,
    "ZoomSet": 30,
    "PrivacyList": 31,
}


def main() -> None:
    root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    header = (root / "src" / "privacy_ids.h").read_text()
    panel = (root / "src" / "privacy_panel.cpp").read_text()
    resource = (root / "resources" / "privacy.rc").read_text()
    browser = (root / "src" / "browser_data.h").read_text()
    host = (root / "src" / "cef_host.cpp").read_text()

    declared = dict(re.findall(r"#define\s+(PRV_\w+|IDD_PRIVACY)\s+(\d+)", header))
    values = list(declared.values())
    if len(values) != len(set(values)):
        raise SystemExit("duplicate numeric id in privacy_ids.h")
    for name in ("IDD_PRIVACY", "PRV_HEADING", "PRV_ROWS", "PRV_STATUS", "PRV_CLOSE"):
        if name not in declared:
            raise SystemExit(f"privacy_ids.h is missing {name}")

    used = set(re.findall(r"\bPRV_[A-Z_]+\b", panel)) | set(
        re.findall(r"\bPRV_[A-Z_]+\b", resource)
    )
    unknown = used - set(declared)
    if unknown:
        raise SystemExit(f"undeclared ids used: {sorted(unknown)}")
    for control in ("PRV_CAMERA", "PRV_MICROPHONE", "PRV_LOCATION", "PRV_NOTIFICATIONS"):
        if control not in used:
            raise SystemExit(f"{control} is declared but never used")
    if "IDD_PRIVACY" not in resource:
        raise SystemExit("the resource does not define the privacy dialog")
    if '../src/privacy_ids.h' not in resource:
        raise SystemExit("privacy.rc must include ../src/privacy_ids.h")

    for name, value in OPS.items():
        if not re.search(rf"\b{name}\s*=\s*{value}\b", browser):
            raise SystemExit(f"BrowserData::Op is missing {name}={value}")
        if not re.search(rf"\b{value}\s*=>\s*Self::{name}\b", (root / "policy" / "src" / "storage_ffi.rs").read_text()):
            raise SystemExit(f"Rust Operation::parse is missing {value} => {name}")
    for operation in ("PrivacyGet", "PrivacySet", "PrivacyInventory", "PrivacyClear", "Backup",
                      "MaintenanceStats", "MaintenancePrune", "MaintenanceCompact"):
        if f"Op::{operation}" not in panel:
            raise SystemExit(f"the panel never sends {operation}")

    # P0: a bounded management list cannot enforce every stored site decision.
    # Both CEF paths must await an exact-host lookup, with document cancellation
    # and a second liveness check after the nested user-confirmation loop.
    if "StoredPermissions(" in host or "LoadPermissions(" in host:
        raise SystemExit("permission decisions must not use a startup list cache")
    queue = host.split("bool QueuePermissionLookup(", 1)[1].split(
        "void ResolvePermissionLookup(", 1
    )[0]
    for required in ("BrowserData::Op::PrivacyGet", "CefString(lookup->host)",
                     "kPendingPermissionLimit", "PermissionLookupAlive(*lookup)"):
        if required not in queue:
            raise SystemExit(f"exact permission lookup lacks {required}")
    for callback in ("OnRequestMediaAccessPermission", "OnShowPermissionPrompt"):
        body = host.split(f"bool {callback}(", 1)[1].split("\n  }", 1)[0]
        if "QueuePermissionLookup(std::move(lookup), requesting_origin)" not in body:
            raise SystemExit(f"{callback} bypasses authoritative storage lookup")
    alive = host.split("bool PermissionLookupAlive(", 1)[1].split("\n  }", 1)[0]
    for required in ("lookup.cancelled", "shutting_down_", "IsSame(lookup.browser)",
                     "GetFrameByIdentifier(lookup.frame_id)", "lookup.frame_url", "lookup.origin"):
        if required not in alive:
            raise SystemExit(f"permission liveness check lacks {required}")
    resolve = host.split("void ResolvePermissionLookup(", 1)[1].split("\n  }", 1)[0]
    if resolve.count("PermissionLookupAlive(lookup)") < 3:
        raise SystemExit("permission grant must revalidate document after prompting")
    for callback in ("OnBeforeClose", "OnBeforeBrowse"):
        body = host.split(f"{callback}(", 1)[1].split("\n  }", 1)[0]
        if "CancelPermissionLookups(" not in body:
            raise SystemExit(f"{callback} leaves permission callbacks alive")
    dismissed = host.split("void OnDismissPermissionPrompt(", 1)[1].split("\n  }", 1)[0]
    if "lookup->completed = true" not in dismissed or "lookup->prompt = nullptr" not in dismissed:
        raise SystemExit("dismissed CEF prompts must never receive a second reply")

    print("privacy_panel_contract: ok")


if __name__ == "__main__":
    main()
