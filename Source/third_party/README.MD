# Source/third_party

Libraries copied into the repository, unmodified, so a build needs no download. Each folder has its own
README with the version, the source, the licence and the checksums; to upgrade one, replace the files
from a newer release and update that README.

| Library | Used by | What it is |
|---|---|---|
| [`sqlite`](sqlite/README.md) | the server | SQLite, the database of `world.db` |
| [`httplib`](httplib/README.md) | the server | cpp-httplib, the web port (the JSON API and the site) |
| [`doctest`](doctest/README.md) | all four programs | the unit test framework |
| [`imgui`](imgui/README.md) | Studio, Sprite Studio | Dear ImGui, their interface |

The libraries only one program or one folder uses live next to it: `Source/Client/third_party` (zlib)
and `Source/Common/third_party` (nanopb, for the protocol of the server and the client).
