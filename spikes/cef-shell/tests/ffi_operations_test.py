"""The C ABI operation table must match on both sides of the FFI.

C++ BrowserData::Op and Rust storage_ffi::Operation are maintained by hand, so a
new operation added to one side only would silently reject or misroute requests
at runtime. This test compares the resolved numeric values.
"""

import pathlib
import re
import sys


def cpp_table(text: str) -> dict[str, int]:
    body = re.search(r"enum class Op[^{]*\{(.*?)\};", text, re.S)
    if not body:
        raise SystemExit("BrowserData::Op not found")
    table: dict[str, int] = {}
    value = 0
    for entry in body.group(1).split(","):
        entry = entry.strip()
        if not entry:
            continue
        name, _, explicit = entry.partition("=")
        name = name.strip()
        if explicit.strip():
            value = int(explicit.strip())
        else:
            value += 1
        if value in table.values() or name in table:
            raise SystemExit(f"duplicate or non-monotonic C++ entry: {name}")
        table[name] = value
    return table


def rust_table(text: str) -> dict[str, int]:
    body = re.search(r"enum Operation \{(.*?)\n\}", text, re.S)
    if not body:
        raise SystemExit("Rust Operation not found")
    arms = re.findall(r"(\d+)\s*=>\s*Self::(\w+),", text)
    if not arms:
        raise SystemExit("Rust Operation::parse not found")
    table = {name: int(value) for value, name in arms}
    declared = []
    for line in body.group(1).splitlines():
        name = re.match(r"\s*([A-Za-z]\w*)", line)
        if name:
            declared.append(name.group(1))
    if sorted(declared) != sorted(table):
        missing = sorted(set(declared) - set(table))
        extra = sorted(set(table) - set(declared))
        raise SystemExit(f"parse table mismatch; missing={missing} extra={extra}")
    return table


def main() -> None:
    root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    cpp = cpp_table((root / "src" / "browser_data.h").read_text())
    rust = rust_table((root / "policy" / "src" / "storage_ffi.rs").read_text())
    if cpp != rust:
        only_cpp = {k: v for k, v in cpp.items() if rust.get(k) != v}
        only_rust = {k: v for k, v in rust.items() if cpp.get(k) != v}
        raise SystemExit(
            f"operation tables differ; C++ only/different={only_cpp} "
            f"Rust only/different={only_rust}"
        )
    print(f"ffi_operations: {len(cpp)} operations match")


if __name__ == "__main__":
    main()
