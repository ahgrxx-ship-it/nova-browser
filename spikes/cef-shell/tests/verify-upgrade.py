"""Verify known 0.9 records after closing the upgraded application."""
import pathlib
import sqlite3
import sys

uri = pathlib.Path(sys.argv[1]).resolve().as_uri() + "?mode=ro"
with sqlite3.connect(uri, uri=True) as db:
    assert db.execute("PRAGMA integrity_check").fetchone() == ("ok",)
    for table in ("bookmarks", "visits"):
        query = f"SELECT 1 FROM {table} WHERE url = ? LIMIT 1"
        assert db.execute(query, ("https://example.com/",)).fetchone(), table
