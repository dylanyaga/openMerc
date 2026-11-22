# SQLite (vendored)

The amalgamation, built into `merc-server` (Phase 5 storage: `world.db`).

- Version: 3.54.1 (2026-10-16), https://sqlite.org/2026/sqlite-amalgamation-3540100.zip
  (SHA3-256 of the zip, as published on sqlite.org/download.html:
  92281c86e2957f9b9305890f9ac04204caa7b677cc868dc326d942689df28e30)
- Licence: public domain (https://sqlite.org/copyright.html)
- SHA-256 of sqlite3.c: 0c657666d819f261cc4007526ad57e1669de9949df7a8ea847aa284a2bf0ee52
- SHA-256 of sqlite3.h: d6c84557261893439b341d2e6c35187ae3ea24fbfd843ad94616f72d89242b8c

Only `sqlite3.c` and `sqlite3.h` from the zip, unmodified. To update, replace
both from a newer amalgamation and record the new hashes here. Compile
options are in Source/Server/Makefile (`SQLITE_FLAGS`).
