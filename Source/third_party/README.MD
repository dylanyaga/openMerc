# Source/third_party

Libraries copied into the repository, unmodified, so a build needs no download. Each folder has its own
README with the version, the source, the licence and the checksums; to upgrade one, replace the files
from a newer release and update that README.

| Library | Used by | What it is |
|---|---|---|
| [`sqlite`](sqlite/README.md) | the server | SQLite, the database of `world.db` |
| [`httplib`](httplib/README.md) | the server | cpp-httplib, the web port (the JSON API, the site and the admin app) |
| [`doctest`](doctest/README.md) | the server and the client | the unit test framework |
| [`imgui`](imgui/README.md) | Studio | Dear ImGui, the editor's interface |

The libraries only one program or one folder uses live next to it: `Source/Client/third_party` (zlib
and libpng) and `Source/Common/third_party` (nanopb, shared by the server and the client).
