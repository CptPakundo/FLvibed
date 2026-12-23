# FLvibed Movies module

Part of FLvibed: read `..\..\CONTRIBUTING.md` first. **What:** startup movies fit the screen (aspect kept, encoded black bars zoomed out of view), the
slices of the movie loop's wait. Whether the movies play is a choice of the install (`startup_movies`, `..\..\core\game\choices\rows.h`);
which intro plays is the install's. `EXE\FLvibed.ini` `[Modules] movies` (absent = follows `subtitles`).

| Path | What |
|---|---|
| `src\api.h` | the host part's and the logic's tables |
| `src\host\main.cpp` | the host part: a client of the router's movie event, the module's logic (opened at the first movie) |
| `src\impl\movies.cpp` | the logic: picture areas, `FitVideo`, the graph's log, the `Sleep` import of Movie.dll |

Core carries what both this module and Subtitles need, so each works alone: `..\..\core\host\moviehooks.*` (Movie.dll's imports, the graph, `movieskip`,
and `router::Client` movie events, this module first) and `..\..\core\game\moviescreen.*` (which movie it is, the window over the video, the fitted
rectangle handed to the lines). The lines and their word times stay in `..\..\modules\subtitles\src\impl\movie.*`. Alone, this module paints the margins and no
lines; Subtitles alone shows the lines over the picture as Movie.dll draws it, once per movie loop pass (about 3 a second: the slices are here).

Row `movie_fit` is in the subtitles' registry, section `[Subtitles]`: read through the bus while that is on, from
`FLSubtitles.ini` at Init without it, so the page has no row for it then. `movie_frames.tsv` stays in `..\..\modules\subtitles\data\`, shipped to `EXE\FLSubtitles\`.
New logic-side patches, window classes or threads need a teardown in `ImplShutdown`: a dev reload frees this code. A faulted module still gets the stop event, for that teardown. Tests: `..\..\tests\game\movie_modules.ps1`. Facts:
`docs\game\README.md` "Movies", `docs\design\subtitles.md` "Movies" (the design).
