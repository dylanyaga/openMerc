# Third-party libraries (vendored)

Built statically into the client by `Source/Client/Makefile`. It replaces the
prebuilt Borland-only zlib 1.1.3 (preserved in the `v2-legacy` tag); the server's ticks are
compressed with it. PNG files are read and written by SDL3.

| Library | Version | Source | Commit |
|---|---|---|---|
| zlib   | 1.3.1  | https://github.com/madler/zlib (tag `v1.3.1`)      | 51b7f2abdade71cd9bb0e7a373ef2610ec6f9daf |

Only the library's sources and licence are copied. Do not edit these files;
upgrade by replacing them from a newer tag and updating this table.
