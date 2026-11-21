# Third-party libraries (vendored)

Built statically into the client by `Source/Client/Makefile`. They replace the
prebuilt Borland-only zlib 1.1.3 / libpng 1.0.8 libraries (preserved in the
`v2-legacy` tag).

| Library | Version | Source | Commit |
|---|---|---|---|
| zlib   | 1.3.1  | https://github.com/madler/zlib (tag `v1.3.1`)      | 51b7f2abdade71cd9bb0e7a373ef2610ec6f9daf |
| libpng | 1.6.44 | https://github.com/pnggroup/libpng (tag `v1.6.44`) | f5e92d76973a7a53f517579bc95d61483bf108c0 |

Only the library sources and licences are copied. libpng's `pnglibconf.h` is
`scripts/pnglibconf.h.prebuilt` from the same tag. Do not edit these files;
upgrade by replacing them from a newer tag and updating this table.
