# cpp-httplib (vendored)

Single-header HTTP server/client, used for merc-server's web port (Phase 5:
the JSON API and the web site, behind a reverse proxy).

- Version: 0.65.0 (https://github.com/yhirose/cpp-httplib, tag v0.65.0, 2026-11-05)
- Licence: MIT (LICENSE)
- SHA-256 of httplib.h: 17d85dcf129d3cc67eefba846608016f43882c9de7fae811a930f9736a10eeaa
- SHA-256 of LICENSE: 4b45cbe16d7b71b89ae6127e26e0d90a029198ca5e958ad8e3d0b8bbed364d8b

Unmodified, built without TLS (Caddy in front does HTTPS). To update,
replace httplib.h and LICENSE from a release tag and record the new hashes.

The server Makefile splits it at build time the way upstream's split.py does
(declarations -> .obj/third_party/httplib/httplib.h, the rest -> httplib.cc,
compiled once): the header-only form cost ~30 s in each file that included
it. An update must keep the two border lines the split relies on.
