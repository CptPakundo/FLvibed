@echo off
rem Builds FLvibed (32-bit, static C runtime: players need no Visual C++ redistributable).
rem Usage: build.cmd [dev|impl|release|sigtool|test|test64|bench|spawnsim|looks|setup]
rem   dev      (default) build\dev\: FLvibed.dll (the modules' hosts: hooks, debug channels) plus the logic of every
rem            module as FLvibedLogic.dll, which hot-reloads in the running game (tools\test\deploy.ps1 -Impl)
rem   impl     only the logic DLL of the dev build
rem   implquick  the same from its changed sources only (after a dev or impl build: tools\build\logic_quick.ps1)
rem   release  build\release\FLvibed.dll: everything in one DLL (FLV_STATIC: logic linked in, no reload)
rem   relink   build\relink\FLvibed.dll: the last release's objects linked without folding, for tools\build\export_check.ps1
rem   sigtool  build\sigtool\sigtool.exe: Freelancer.exe signatures for core\flexe.h (tools\build\sigtool\sigtool.cpp)
rem   flhook   build\flhook\flvibed_server.dll: the FLHook 4.0 plugin a server installs to tell FLvibed's clients what it
rem            allows the autopilot (server\flhook\README.md)
rem   mptest   build\mptest\flmptest.dll + flmplaunch.exe: TEST-ONLY helpers for the local multiplayer setup (tools\test\mptest\README.md);
rem            never shipped
rem   test     build\test\fltest.exe: the host-free unit tests (tests\unit\*.cpp + the pure core sources, compiled plain with
rem            tests\unit\space_stub.cpp for the game), then runs them; exit code = the tests'. `build.cmd test "<install>"`
rem            names the install for the data tests (else FLVIBED_INSTALL, else Install\Freelancer HD Edition; absent =
rem            those tests are skipped); also the HUD 2 draw kit's host-free files with the bench's list back end.
rem            The map layout sweep runs here on its BUILT-IN words (this script sets FLVIBED_SWEEP_BUILTIN=1, explicit); a
rem            release's full sweep over build\bench\texts.tsv: FLVIBED_SWEEP_FULL=1 build.cmd test (or fltest.exe
rem            directly), and without texts.tsv that is NOT RUN, exit 1 (fail closed).
rem            While ..\.flvibed\features_first.flag stands every unit target below only LINKS, says so and exits 0;
rem            FLVIBED_RUN_UNIT=1 runs them (:unitrun; the package, the export check, the nets and lane.ps1 set it)
rem   testasan build\testasan\fltest.exe: the same host-free tests built with AddressSanitizer (/fsanitize=address: out of
rem            bounds, use after free, double free) and run; never the shipped DLL. Exit code = the tests' or ASan's
rem   testubsan build\testubsan\fltest.exe: the same host-free tests built by clang-cl (VS component "C++ Clang Compiler for Windows")
rem            with UndefinedBehaviorSanitizer in trap mode, 32-bit, and run; never the shipped DLL. Exit code = the tests', or 2989 (0x0BAD) on a failed check
rem   test64   build\test64\fltest.exe: the same host-free tests built for x64 (the same flags, MSVC's x64 tools) and run: keeps the
rem            shared code 64-bit clean for REM's 64-bit engine (docs\research\rem_freelancer.md "x64 unit build"); never a shipped
rem            binary. Tests of x86 code itself skip there (tests\test.h Need32Bit)
rem   analyze  build\analyze\analyze.log: MSVC /analyze over the release DLL's own sources (compile only, no link);
rem            tools\build\analyze_check.ps1 compares the log with tools\build\analyze_baseline.txt (a ratchet: only new warnings fail)
rem   bench    build\bench\flbench.exe: the design bench (tools\bench\bench.cpp; no game, no device)
rem   world    build\world\flworld.exe: the rules world (tools\bench\world\world.cpp): an install's own Common, Server and
rem            Content driven as the single-player client does, with no Freelancer.exe and no window
rem   spawnsim build\spawnsim\flspawnsim.exe: the offline encounter spawn simulator (GitHub #61, tools\research\spawnsim\main.cpp; no game)
rem   looks    build\looks\flreticlelooks.exe: the holographic reticle's looks resolved over an install's DATA (GitHub 86,
rem            tools\research\reticle_looks.cpp; no game); build\looks\flshipshapes.exe: every ship's outline over an install's DATA
rem            (the threat sphere, tools\research\ship_shapes.cpp; no game)
rem Each module source is compiled through a generated wrapper that puts it into its own namespace
rem (flv_<module>_<host|impl>, core\pre.h), so the modules link into one DLL without clashing names. core\game and the
rem core sources of the logic are compiled once, at global scope (:wraplogic); the host has one instance of them too, in
rem namespace flv_host (:wraphost). /MP compiles the sources
rem of each cl invocation in parallel (measured 24 Oct 2026: a full dev build 69 s -> 15 s, release 13 s).
setlocal
set TARGET=%1
if "%TARGET%"=="" set TARGET=dev

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
if exist "%VSWHERE%" (
  for /f "usebackq tokens=*" %%i in (`call "%VSWHERE%" -latest -products * -property installationPath`) do set "VSPATH=%%i"
)
if not defined VSPATH (
  echo Visual Studio with C++ tools not found
  exit /b 1
)
rem The toolset is pinned for every target (the maintainer, 6 Nov 2026): VS 2026's default no longer targets Windows 7, and its headers have no Windows 7
rem level. A missing pin stops the build; so does a toolset whose yvals_core.h lost that level. tools\build\win7_check.ps1 refuses a binary with a newer part.
set MSVC_PIN=14.44
set "VCToolsVersion="
rem (the x86 tools for every target but test64)
set VCARCH=x86
if /i "%TARGET%"=="test64" set VCARCH=x64
call "%VSPATH%\VC\Auxiliary\Build\vcvarsall.bat" %VCARCH% -vcvars_ver=%MSVC_PIN% >nul 2>nul
if not defined VCToolsVersion goto badtoolset
echo %VCToolsVersion%| findstr /b /c:"%MSVC_PIN%." >nul || goto badtoolset
findstr /c:"_STL_WIN32_WINNT_WIN7" "%VCToolsInstallDir%include\yvals_core.h" >nul || goto badtoolset

cd /d "%~dp0"
set CFLAGS=/nologo /MP /std:c++17 /O2 /MT /EHsc /W4 /Zi /D_CRT_SECURE_NO_WARNINGS /Icore
set LFLAGS=/DLL /DEBUG /OPT:REF /OPT:ICF /MAP
set LIBS=user32.lib kernel32.lib gdi32.lib gdiplus.lib ole32.lib ws2_32.lib
rem SDL3 (the opt-in gamepad backend `pad_backend` 1, modules\controller\src\host\sdlpad.cpp): a static library in
rem the controller HOST only (its wrappers define FLV_SDL3, core\pre.h), built once per version by tools\build\sdl3\build_sdl3.cmd
rem into build\sdl3\<version>\ (cached; the source: tools\build\sdl3\fetch_sdl3.ps1). Its headers are external (no warnings).
set SDL3_VER=3.4.18
set SDL3_DIR=build\sdl3\%SDL3_VER%
set SDL3_CFLAGS=/external:I %SDL3_DIR%\include /external:W0
set SDL3_LIBS=%SDL3_DIR%\lib\SDL3-static.lib winmm.lib setupapi.lib shell32.lib advapi32.lib oleaut32.lib version.lib imm32.lib uuid.lib

if /i "%TARGET%"=="release" goto release
if /i "%TARGET%"=="sigtool" goto sigtool
if /i "%TARGET%"=="mptest" goto mptest
if /i "%TARGET%"=="relink" goto relink
if /i "%TARGET%"=="padprobe" goto padprobe
if /i "%TARGET%"=="flhook" goto flhook
if /i "%TARGET%"=="setup" goto setup
if /i "%TARGET%"=="test" goto test
if /i "%TARGET%"=="testasan" goto testasan
if /i "%TARGET%"=="testubsan" goto testubsan
if /i "%TARGET%"=="test64" goto test64
if /i "%TARGET%"=="analyze" goto analyze
if /i "%TARGET%"=="bench" goto bench
if /i "%TARGET%"=="spawnsim" goto spawnsim
if /i "%TARGET%"=="world" goto world
if /i "%TARGET%"=="looks" goto looks
if /i "%TARGET%"=="impl" goto impl
if /i "%TARGET%"=="implquick" goto implquick
if /i not "%TARGET%"=="dev" (
  echo unknown target %TARGET%: dev, impl, implquick, release, relink, sigtool, flhook, mptest, test, testasan, testubsan, test64, analyze, bench, world, spawnsim, looks or setup
  exit /b 1
)

rem ---------------------------------------------------------------- dev
call tools\build\sdl3\build_sdl3.cmd %SDL3_VER% || exit /b 1
call :clean dev
call :wraphost dev
call :link dev "" || exit /b 1
:impl
call :logicdll || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- implquick
rem The dev build's logic again from its changed sources only (tools\build\logic_quick.ps1 picks them by the header lists :logicdll
rem keeps): the same objects, flags and link as impl, for a HUD 2 edit reloaded in a running game (tools\bench\world.cpp `hot`).
rem Each step's clock into build\dev\logic_quick_times.txt (the world's `hot` says them).
:implquick
> build\dev\logic_quick_times.txt echo start %TIME%
if exist build\dev\wraplogic_q rmdir /s /q build\dev\wraplogic_q
mkdir build\dev\wraplogic_q
call :wraplogic dev wraplogic_q
>> build\dev\logic_quick_times.txt echo wrapped %TIME%
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build\logic_quick.ps1 -Fresh build\dev\wraplogic_q -Wrap build\dev\wraplogic -Obj build\dev\obj\FLvibedLogic -Rsp build\dev\logic_quick.rsp -Dll build\dev\FLvibedLogic.dll >> build\dev\logic_quick_times.txt
if errorlevel 3 exit /b 0
if errorlevel 2 goto impl
if errorlevel 1 exit /b 1
>> build\dev\logic_quick_times.txt echo checked %TIME%
set QUICK_N=0
for %%r in (build\dev\logic_quick.rsp) do set QUICK_N=%%~zr
if %QUICK_N% GTR 0 (
  cl %CFLAGS% /c /Fo:build\dev\obj\FLvibedLogic\ /Fd:build\dev\obj\FLvibedLogic\ /sourceDependencies build\dev\obj\FLvibedLogic\deps @build\dev\logic_quick.rsp || exit /b 1
)
>> build\dev\logic_quick_times.txt echo compiled %TIME%
rem (linked incrementally, its own .ilk: the full link of the logic took 5 s on a quiet PC and 36-52 s on a busy one, 9 Dec 2026; the same
rem objects and code as impl, without impl's folding of identical functions and without its .map, which nothing reads)
link /nologo /DLL /DEBUG:FASTLINK /INCREMENTAL /OPT:NOREF /OPT:NOICF /OUT:build\dev\FLvibedLogic.dll /PDB:build\dev\FLvibedLogic.pdb /ILK:build\dev\FLvibedLogic.ilk build\dev\obj\FLvibedLogic\*.obj %LIBS% || exit /b 1
>> build\dev\logic_quick_times.txt echo linked %TIME%
exit /b 0

rem ---------------------------------------------------------------- release
:release
call tools\build\sdl3\build_sdl3.cmd %SDL3_VER% || exit /b 1
call :clean release
call :wraphost release
call :wraplogic release wrap
call :link release "/DFLV_STATIC" || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- relink
rem The last release's objects and libraries linked once more by the release's own line, without the folding of identical functions and
rem without debug information: the image whose every byte tools\build\same_code.py compares (nothing else reads it).
:relink
if not exist build\release\obj\flvibed\flvibed.res (
  echo relink needs build\release's objects: build.cmd release first
  exit /b 1
)
if not exist build\relink mkdir build\relink
link /nologo %LFLAGS% /DEBUG:NONE /OPT:NOICF /Brepro /OUT:build\relink\FLvibed.dll build\release\obj\flvibed\*.obj build\release\obj\flvibed\flvibed.res %LIBS% %SDL3_LIBS% || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- padprobe
:padprobe
rem TEST ONLY, no game and no device: the controller host's SDL backend (modules\controller\src\host\sdlpad.cpp) compiled
rem plain into a console program that drives SDL's virtual pads (each program's top says what it proves). Run: build\padprobe\gyro_probe.exe, build\padprobe\steam_probe.exe
call tools\build\sdl3\build_sdl3.cmd %SDL3_VER% || exit /b 1
if not exist build\padprobe\obj mkdir build\padprobe\obj
cl %CFLAGS% %SDL3_CFLAGS% /Imodules /Fo:build\padprobe\obj\ /Fd:build\padprobe\obj\ tools\test\padprobe\gyro_probe.cpp ^
   /link /DEBUG /OUT:build\padprobe\gyro_probe.exe /PDB:build\padprobe\gyro_probe.pdb %LIBS% %SDL3_LIBS% || exit /b 1
cl %CFLAGS% %SDL3_CFLAGS% /Imodules /Fo:build\padprobe\obj\ /Fd:build\padprobe\obj\ tools\test\padprobe\steam_probe.cpp ^
   /link /DEBUG /OUT:build\padprobe\steam_probe.exe /PDB:build\padprobe\steam_probe.pdb %LIBS% %SDL3_LIBS% || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- sigtool
:flhook
if not exist build\flhook\obj mkdir build\flhook\obj
lib /nologo /def:server\flhook\FLHook.def /machine:x86 /out:build\flhook\obj\FLHook.lib >nul || exit /b 1
cl %CFLAGS% /Fo:build\flhook\obj\ /Fd:build\flhook\obj\ server\flhook\flvibed_server.cpp ^
   /link %LFLAGS% /OUT:build\flhook\flvibed_server.dll /PDB:build\flhook\flvibed_server.pdb %LIBS% build\flhook\obj\FLHook.lib || exit /b 1
exit /b 0

:mptest
if not exist build\mptest\obj mkdir build\mptest\obj
cl %CFLAGS% /Fo:build\mptest\obj\ /Fd:build\mptest\obj\ tools\test\mptest\flmptest.cpp ^
   /link %LFLAGS% /OUT:build\mptest\flmptest.dll /PDB:build\mptest\flmptest.pdb %LIBS% advapi32.lib || exit /b 1
cl %CFLAGS% /Fo:build\mptest\obj\ /Fd:build\mptest\obj\ tools\test\mptest\flmplaunch.cpp ^
   /link /DEBUG /OUT:build\mptest\flmplaunch.exe /PDB:build\mptest\flmplaunch.pdb %LIBS% || exit /b 1
exit /b 0

:sigtool
if not exist build\sigtool\obj mkdir build\sigtool\obj
cl %CFLAGS% /Fo:build\sigtool\obj\ /Fd:build\sigtool\obj\ tools\build\sigtool\sigtool.cpp core\hook.cpp core\log.cpp ^
   /link /DEBUG /OUT:build\sigtool\sigtool.exe /PDB:build\sigtool\sigtool.pdb %LIBS% || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- setup
:setup
rem The players' installer / uninstaller (tools\setup): carries build\release\FLvibed.dll and the shipped data as
rem resources, so it needs a release build first (tools\build\package.ps1 runs both).
if not exist build\release\FLvibed.dll (
  echo setup needs build\release\FLvibed.dll: build.cmd release first
  exit /b 1
)
if not exist build\setup\obj mkdir build\setup\obj
rc /nologo /Icore /fo build\setup\obj\setup.res tools\setup\setup.rc || exit /b 1
rem the house typefaces (EXE\FLvibed\typefaces\): every file of modules\hud\data\typefaces\ and the type scheme, listed from the
rem folder as resources from id 1001 (typefaces.rc) and setup.cpp's rows for them (typefaces_payload.h, kTypefaces)
set TFID=1000
> build\setup\obj\typefaces.rc echo // generated by build.cmd setup: the house typefaces
> build\setup\obj\typefaces_payload.h echo static const Payload kTypefaces[] = { // generated by build.cmd setup
for %%f in (modules\hud\data\typefaces\*) do call :setuptf "modules/hud/data/typefaces/%%~nxf" "typefaces\\%%~nxf"
call :setuptf "tools/bench/type_scheme.tsv" "typefaces\\type_scheme.tsv"
rem and the new flight HUD's looks (EXE\FLvibed\looks\): every file of modules\hud\data\looks\
for %%f in (modules\hud\data\looks\*) do call :setuptf "modules/hud/data/looks/%%~nxf" "looks\\%%~nxf"
>> build\setup\obj\typefaces_payload.h echo };
rc /nologo /fo build\setup\obj\typefaces.res build\setup\obj\typefaces.rc || exit /b 1
cl %CFLAGS% /DUNICODE /D_UNICODE /Ibuild\setup\obj /Fo:build\setup\obj\ /Fd:build\setup\obj\ tools\setup\setup.cpp build\setup\obj\setup.res build\setup\obj\typefaces.res ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /DEBUG /OUT:build\setup\FLvibed-Setup.exe /PDB:build\setup\FLvibed-Setup.pdb ^
   %LIBS% comctl32.lib shell32.lib advapi32.lib version.lib || exit /b 1
exit /b 0

:setuptf <path from the root> <path under EXE\FLvibed\, its backslashes doubled>
set /a TFID+=1
>> build\setup\obj\typefaces.rc echo %TFID% RCDATA "%~1"
>> build\setup\obj\typefaces_payload.h echo     {%TFID%, L"FLvibed\\%~2"},
exit /b 0

rem ---------------------------------------------------------------- test
:test
rem The tests and the core sources they exercise, plain (no namespace wrapper, no pre.h): mission (its CreateID is in-tree,
rem core\game\flhash.cpp), mission_live (its walk over a fake memory), ini, utf, avoid, route, flight, the pad presets;
rem tests\unit\space_stub.cpp stands in for space.cpp (the game), tests\unit\presets_test.cpp for the glyph names; the situation
rem assessor (A37 S1: situation.cpp, the job table core\game\jobs.cpp) over the recorded snapshots tests\unit\fixtures\situation,
rem the arbiter's rules (A37 S3: situation_rules.cpp), the goal queue (A37 S6: goalqueue.cpp), the executor's pure half
rem (A37 S7: situation_exec.cpp), LOOK's pure verdict (L0: lookahead.cpp), ASH-RIDE's pure half (ash_ride.cpp).
set TCFG=test
set TFLAGS=
set TLFLAGS=
goto testbuild
:testasan
rem The same tests with AddressSanitizer (offline unit C, 17 Nov 2026; MSVC's x86 ASan, its runtime DLL found on the
rem vcvars PATH). Frame pointers kept for readable stacks; the views below compile under it too. A report stops the run.
rem Large-address-aware (audit 206, 17 Nov 2026): ASan's allocator never gives freed memory back and holds 256 MB of it in
rem quarantine, so the 153-test run peaks at 2.3 GB and stopped "out of memory" at the 2 GB limit of a plain 32-bit exe
rem (in pages_sweep). With the flag the exe gets 4 GB on 64-bit Windows; ASan still catches errors above 2 GB (canary).
set TCFG=testasan
set TFLAGS=/fsanitize=address /Oy-
set TLFLAGS=/LARGEADDRESSAWARE
goto testbuild
:test64
rem The same tests for x64 (23 Nov 2026, REM's 64-bit engine: docs\research\rem_freelancer.md "x64 unit build + seeds"): the x64
rem tools (VCARCH above), the same flags and sources. The structs' size pins carry an x64 value where it differs (core\fields.h
rem FLV_ARCH_SIZE); the tests of x86 machine code or the 32-bit address space skip (tests\test.h Need32Bit).
set TCFG=test64
rem (/bigobj: bench_rich_test.cpp's x64 object passes COFF's section limit, C1128 - 19 Dec 2026)
set TFLAGS=/bigobj
set TLFLAGS=
goto testbuild
:testubsan
rem The same tests with UndefinedBehaviorSanitizer (offline unit C2, 17 Nov 2026) built by clang-cl, the VS component "C++ Clang
rem Compiler for Windows" (nothing else is installed), for the tests' own 32-bit target. TRAP mode: clang-cl ships no 32-bit
rem sanitizer runtime, so a failed check executes a trap instruction; tools\build\ubsan\trapmap.cpp (linked in here only) catches it and
rem prints the check, the function and the callers from the PDB. Checks: -fsanitize=undefined (shifts, signed overflow, null, bounds,
rem bool / enum, ...) + float-cast-overflow. Off by design: `function` (reads the 8 bytes before a called function: the hook tests call
rem hand-made code) and `alignment` (x86-only code reads and patches machine code and game memory through casts: formal UB, defined
rem on the target). UBSAN_EXTRA adds flags after these (e.g. -fsanitize=alignment, -fsanitize=unsigned-integer-overflow: both trap
rem at once on deliberate code, str::Trim's npos + 1 and the hash loops, so they are off).
rem Warnings are off (-w; UBSAN_WARN=-Wall with UB_SHOW=1 shows them): this target looks for runtime faults, not diagnostics.
rem clang-cl has no /MP: tools\build\ubsan\compile.ps1 compiles the sources 8 at a time (one clang-cl over all of them took 190 s).
set "UB_CC=%VSPATH%\VC\Tools\Llvm\x64\bin\clang-cl.exe"
if not exist "%UB_CC%" (
  echo testubsan needs clang-cl: Visual Studio Installer, Individual components, "C++ Clang Compiler for Windows" ^(%UB_CC%^)
  exit /b 1
)
if not defined UBSAN_WARN set UBSAN_WARN=-w
set TCFG=testubsan
set "UB_FLAGS=/nologo /std:c++17 /O2 /MT /EHsc /Zi /D_CRT_SECURE_NO_WARNINGS /Icore --target=i686-pc-windows-msvc -fsanitize=undefined,float-cast-overflow -fno-sanitize=function,alignment -fsanitize-trap=all -fno-sanitize-merge %UBSAN_EXTRA% %UBSAN_WARN% /Oy-"
if not exist build\%TCFG%\obj mkdir build\%TCFG%\obj
del /q build\%TCFG%\obj\*.obj build\%TCFG%\obj\*.log 2>nul
call :testsources || exit /b 1
> build\%TCFG%\link.txt (for %%f in (tests\unit\*.cpp tools\build\ubsan\trapmap.cpp %TSRC%) do echo %%f)
rem The pages' views are linked (tests\unit\sources.d\43_hud_pages.lst, for the pages' layout sweep): no view is left to compile alone.
type nul > build\%TCFG%\views.txt
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build\ubsan\compile.ps1 -Link build\%TCFG%\link.txt -Views build\%TCFG%\views.txt -Out build\%TCFG%\obj -Rsp build\%TCFG%\objs.rsp || exit /b 1
"%UB_CC%" --target=i686-pc-windows-msvc /nologo /Fe:build\%TCFG%\fltest.exe @build\%TCFG%\objs.rsp /link /DEBUG /PDB:build\%TCFG%\fltest.pdb %LIBS% || exit /b 1
call :unitrun %2
exit /b %ERRORLEVEL%
:unitrun <install, optional>
rem The unit exe just linked: run, its exit code this one's; or LINKED ONLY (exit 0, said in one line) while the local state's
rem features_first.flag stands, unless FLVIBED_RUN_UNIT=1 asks for the run. The state folder as tools\test\lane.ps1 StateDir: FLVIBED_STATE_DIR,
rem else .flvibed beside the main checkout (from a lane too); a clone with none there runs them.
set "RUN_STATE=%FLVIBED_STATE_DIR%"
if not defined RUN_STATE for /f "usebackq delims=" %%g in (`git rev-parse --path-format^=absolute --git-common-dir 2^>nul`) do for %%m in ("%%g\..\..") do set "RUN_STATE=%%~fm\.flvibed"
if not "%FLVIBED_RUN_UNIT%"=="1" if defined RUN_STATE if exist "%RUN_STATE%\features_first.flag" (
  echo unit tests: LINKED ONLY, not run: "%RUN_STATE%\features_first.flag" stands ^(FLVIBED_RUN_UNIT=1 runs them^)
  exit /b 0
)
rem (the set on its own line: in `if not defined X set Y& run` the run belongs to the if, and FLVIBED_SWEEP_FULL=1 ran nothing, 17 Nov to 17 Dec 2026)
if not defined FLVIBED_SWEEP_FULL set FLVIBED_SWEEP_BUILTIN=1
build\%TCFG%\fltest.exe %1
exit /b %ERRORLEVEL%
:testsources
rem the host-free sources the unit builds compile besides tests\unit\*.cpp: every path in tests\unit\sources.d\*.lst (one per line, # comments),
rem in file-name order. A test that needs a new pure source adds a new .lst file there; this script is not edited (lanes collided on it).
set "TSRC="
for %%l in (tests\unit\sources.d\*.lst) do for /f "usebackq eol=# tokens=*" %%s in ("%%l") do call set "TSRC=%%TSRC%% %%s"
if not defined TSRC (
  echo no host-free test sources: tests\unit\sources.d\*.lst is missing or empty
  exit /b 1
)
exit /b 0
:testbuild
rem The unit builds' debug info goes into each .obj (/Z7), not into one shared compiler PDB (/Zi's build\<cfg>\obj\vc140.pdb, written by
rem every parallel cl of /MP through the machine-wide mspdbsrv.exe): `error C2471: cannot update program database vc140.pdb` hit every
rem source of 4 of 15 builds in a row (17 Nov 2026, audit 176 U0) when that PDB or its server was unavailable. The shipped DLL's flags are
rem unchanged (this is the unit builds' copy of CFLAGS only; the link still writes fltest.pdb).
set "CFLAGS=%CFLAGS:/Zi=/Z7%"
if not exist build\%TCFG%\obj mkdir build\%TCFG%\obj
call :testsources || exit /b 1
cl %CFLAGS% %TFLAGS% /Fo:build\%TCFG%\obj\ tests\unit\*.cpp %TSRC% ^
   /link /DEBUG %TLFLAGS% /OUT:build\%TCFG%\fltest.exe /PDB:build\%TCFG%\fltest.pdb %LIBS% || exit /b 1
rem The pages' views, compiled alone (audit 70b F1b): a view builds from the draw kits and its model, nothing of the game.
if not exist build\%TCFG%\obj\views mkdir build\%TCFG%\obj\views
for /d %%d in (modules\hud\src\pages\*) do if exist "%%d\*_view.cpp" (
  cl %CFLAGS% %TFLAGS% /c /Fo:build\%TCFG%\obj\views\ "%%d\*_view.cpp" || exit /b 1
)
call :unitrun %2
exit /b %ERRORLEVEL%

rem ---------------------------------------------------------------- analyze
:analyze
rem MSVC /analyze (offline unit C) over what the release DLL compiles: the same wrappers, /DFLV_STATIC, compile only.
rem The warnings go to build\analyze\analyze.log, not the console; the build fails only when a source does not compile.
rem tools\build\analyze_check.ps1 runs this target and compares the log with tools\build\analyze_baseline.txt.
call tools\build\sdl3\build_sdl3.cmd %SDL3_VER% || exit /b 1
call :clean analyze
call :wraphost analyze
call :wraplogic analyze wrap
cl %CFLAGS% %SDL3_CFLAGS% /DFLV_STATIC /analyze /analyze:external- /external:anglebrackets /external:W0 /c ^
   /Fo:build\analyze\obj\flvibed\ /Fd:build\analyze\obj\flvibed\ core\flvibed.cpp core\loader.cpp core\settings_bus.cpp core\hud_bus.cpp core\fluf.cpp build\analyze\wrap\*.cpp ^
   > build\analyze\analyze.log 2>&1 || (
  findstr /r /c:": error " /c:"fatal error" build\analyze\analyze.log
  exit /b 1
)
exit /b 0

rem ---------------------------------------------------------------- spawnsim
:spawnsim
rem The offline spawn simulator: its host-free core and ini loader (core\game\spawnsim*.cpp) with the ini reader, compiled plain.
if not exist build\spawnsim\obj mkdir build\spawnsim\obj
cl %CFLAGS% /Fo:build\spawnsim\obj\ /Fd:build\spawnsim\obj\ tools\research\spawnsim\main.cpp core\game\spawnsim.cpp core\game\spawnsim_ini.cpp core\game\influence.cpp core\game\flhash.cpp core\game\ini.cpp ^
   /link /DEBUG /OUT:build\spawnsim\flspawnsim.exe /PDB:build\spawnsim\flspawnsim.pdb %LIBS% || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- world
:world
rem The rules world (bench R1-1): a console program that loads an install's Common.dll, Server.dll and Content.dll and is
rem their client (its two exports are the ones Server.dll's Startup asks for). A fixed base clear of Freelancer.exe's image
rem (0x400000, which it holds unmapped) and of the game's DLLs (0x6260000-0x6FE5000).
if not exist build\world\obj mkdir build\world\obj
cl %CFLAGS% /Fo:build\world\obj\ /Fd:build\world\obj\ tools\bench\world\world.cpp ^
   /link /DEBUG /DYNAMICBASE:NO /BASE:0x01000000 /OUT:build\world\flworld.exe /PDB:build\world\flworld.pdb %LIBS% shell32.lib advapi32.lib winmm.lib || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- looks
:looks
rem The reticle's look resolver (core\game\screens\reticle_look.cpp) over an install's files, with the readers it uses, compiled plain.
if not exist build\looks\obj mkdir build\looks\obj
cl %CFLAGS% /Fo:build\looks\obj\ /Fd:build\looks\obj\ tools\research\reticle_looks.cpp core\game\screens\reticle_look.cpp core\game\screens\motif_trace.cpp core\game\flhash.cpp core\game\ini.cpp core\game\utf.cpp ^
   /link /DEBUG /OUT:build\looks\flreticlelooks.exe /PDB:build\looks\flreticlelooks.pdb %LIBS% || exit /b 1
rem The threat sphere's ship outlines (core\game\shipshape.cpp) the same way.
if not exist build\looks\shapes mkdir build\looks\shapes
cl %CFLAGS% /Fo:build\looks\shapes\ /Fd:build\looks\shapes\ tools\research\ship_shapes.cpp core\game\shipshape.cpp core\game\flhash.cpp core\game\ini.cpp core\game\utf.cpp ^
   /link /DEBUG /OUT:build\looks\flshipshapes.exe /PDB:build\looks\flshipshapes.pdb %LIBS% || exit /b 1
exit /b 0

rem ---------------------------------------------------------------- bench
:bench
rem The design bench (tools\bench\bench.cpp, FORMAT.md): HUD 2's draw kit core\ui\hud2_kit.cpp with no game and no
rem device, compiled plain like the tests, the list back end tools\bench\kitlist.cpp in place of hud2_kit_d3d8.cpp;
rem the fonts by core\game\fontraster (the game's GDI path), the faces by gamefont::LoadFrom, the icons by flicons_decode.
rem HUD 2's game-free core (B5a: `flbench replay` runs recorded frames through Step and Draw) is its own library since B6
rem (audit 321_ section 6): build\bench\flbench_hud2.dll, the five sources below and its entry, which `flbench serve`
rem builds again and reloads when one of them is saved (tools\bench\core\core_api.h, hot.cpp). It draws with the
rem program's kit: flbench.exe exports what the core calls (core\exports.ps1 writes flbench.def from the objects). An
rem object is compiled again only when what it is built from changed (INCREMENTAL below); each source's headers go to
rem build\bench\*\deps\ (the server's watcher reads them), the compiler's environment and this recipe to build\bench\core\
rem (the server compiles with them, so a reload pays no vcvarsall).
for %%d in (build\bench\obj build\bench\obj\deps build\bench\core\obj build\bench\core\deps) do if not exist %%d mkdir %%d
rem The library is compiled with FLV_BENCH_TUNE: its FLV_TUNE_F constants are live slots there (core\ui\tune.h, core\tune.cpp).
rem The arch's builder (modules\hud\src\reticle_view.cpp, U-G) is one of them: a save of it reloads too, its knobs are live.
rem HUD 2's new renderer is in the library too (hotcore, 9 Dec 2026): EVERY source of modules\hud\src\h2\ and of
rem tools\bench\flight\, its host and drawing on the bench (BENCH_CORE_GLOBS: a new file there joins with no edit here, the
rem server's watcher and `flbench hot` add it the same way) and tools\bench\core\h2_lib.cpp (h2core.cpp's `flbench core` and the Live place's model and picture, live_model.h): the
rem program includes no header of the renderer, so a save of any of them reloads the library and never builds the whole bench.
rem INCREMENTAL (9 Dec 2026: every bench build compiled all ~110 objects, 62-129 s, and each lane paid that after every sync):
rem tools\build\benchinc.ps1 compiles a source only when its object's stamp no longer holds (the content hashes of the source
rem and every header under the root it includes, the flags and the toolset, the object's own hash), drops the objects of
rem sources that left the lists, and links each output only when its inputs changed. The objects carry their debug
rem information (/Z7: no shared compiler PDB, whose server failed under load, C1090 / LNK1201) and __FILE__ relative to the
rem root (/d1trimfile), so a lane takes main's objects for the files it has unchanged (tools\test\lane.ps1 new / sync).
set BENCH_CFLAGS=%CFLAGS:/Zi=/Z7%
set BENCH_CORE=core\ui\linebreak.cpp modules\hud\src\hud2_frame.cpp modules\hud\src\hud2_parts.cpp modules\hud\src\hud2_target.cpp modules\hud\src\hud2_cue.cpp modules\hud\src\hud2_click_draw.cpp modules\hud\src\reticle_view.cpp core\game\shipshape.cpp tools\bench\core\core_dll.cpp tools\bench\core\tune.cpp tools\bench\core\h2_lib.cpp
set BENCH_CORE_GLOBS=modules\hud\src\h2 tools\bench\flight
for %%g in (%BENCH_CORE_GLOBS%) do for %%f in (%%g\*.cpp) do call set "BENCH_CORE=%%BENCH_CORE%% %%g\%%~nxf"
set BENCH_CORE_CFLAGS=%BENCH_CFLAGS% /DFLV_BENCH_TUNE
set BENCH_PROG=tools\bench\bench.cpp tools\bench\serve.cpp tools\bench\placeset.cpp tools\bench\looklive.cpp tools\bench\kitlist.cpp tools\bench\fldl_write.cpp tools\bench\replay.cpp tools\bench\texts.cpp tools\bench\watch.cpp tools\bench\binds.cpp tools\bench\files.cpp ^
   core\ui\hud2_kit.cpp core\ui\hud2_kit_fldl.cpp core\game\fontraster.cpp core\game\letters.cpp core\game\gamefont.cpp core\game\flicons_decode.cpp core\game\utf.cpp core\game\ini.cpp core\log.cpp ^
   core\game\screens\reticle_look.cpp core\game\screens\motif_trace.cpp core\game\flhash.cpp core\game\render_blocks.cpp core\game\fontcache.cpp core\game\itemicon.cpp ^
   tools\bench\core\core_proxy.cpp tools\bench\core\hot.cpp tools\bench\edit.cpp ^
   tools\bench\plugins\hud2_pages.cpp tools\bench\plugins\hud2_press.cpp modules\hud\src\skinkit.cpp modules\hud\src\chiplook.cpp ^
   modules\hud\src\pages\dealers\inventory_view.cpp modules\hud\src\pages\dealers\market_view.cpp modules\hud\src\pages\dealers\prices_view.cpp ^
   modules\hud\src\pages\dealers\repair_view.cpp modules\hud\src\pages\dealers\shiptrade_view.cpp modules\hud\src\pages\dealers\status_view.cpp ^
   modules\hud\src\pages\neuronet\board_view.cpp modules\hud\src\pages\neuronet\death_view.cpp modules\hud\src\pages\neuronet\info_view.cpp ^
   modules\hud\src\pages\neuronet\mlog_view.cpp ^
   modules\hud\src\navmap_scene.cpp modules\hud\src\navmap_record.cpp ^
   modules\hud\src\nnstrip_view.cpp modules\hud\src\h2\h2_typefaces.cpp modules\hud\src\h2\h2_lookfile.cpp
rem (h2_typefaces.cpp and h2_lookfile.cpp, the type scheme's one reader and the look files' pieces it stands on, are the
rem program's too: `flbench type` reads the scheme as the game does, tools\bench\typescheme.h. Their headers are light, the
rem painter's is not among them (h2_lookfile.cpp's own include, h2_text.h, is the one header of the renderer the program
rem compiles); the library keeps its own copy: a save of them reloads the library, the program takes it at its next build.)
> build\bench\core\sources.txt (for %%s in (%BENCH_CORE%) do echo %%s)
> build\bench\obj\sources.txt (for %%s in (%BENCH_PROG%) do echo %%s)
rem (the compiles, exports.ps1's flbench.def and the two links, each only when needed: benchinc.ps1's header)
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build\benchinc.ps1 -Root "%CD%" -CoreList build\bench\core\sources.txt -CoreFlags "%BENCH_CORE_CFLAGS%" ^
   -ProgList build\bench\obj\sources.txt -ProgFlags "%BENCH_CFLAGS% /bigobj" -Libs "%LIBS%" || exit /b 1
rem env.txt: the environment of the fast reload's cl and link (tools\bench\core\hot.cpp Load), these names and no other: whoever
rem builds may hold secrets in the rest. Tried name by name, 10 Dec 2026: without any of INCLUDE LIB PATH SystemRoot a reload
rem fails; TMP is the compiler's folder; the endpoint is buildlock.ps1's program-database server, for the link.
> build\bench\core\env.txt cmd /v:on /d /c "for %%v in (_MSPDBSRV_ENDPOINT_ INCLUDE LIB PATH SystemRoot TMP) do @if defined %%v echo %%v=!%%v!"
> build\bench\core\recipe.txt (
  echo cflags %BENCH_CORE_CFLAGS%
  echo libs %LIBS%
  for %%g in (%BENCH_CORE_GLOBS%) do echo glob %%g
  for %%s in (%BENCH_CORE%) do echo src %%s
)
exit /b 0

rem ---------------------------------------------------------------- helpers
:clean <config>
if exist build\%1\wrap rmdir /s /q build\%1\wrap
if exist build\%1\obj\flvibed rmdir /s /q build\%1\obj\flvibed
mkdir build\%1\wrap
mkdir build\%1\obj\flvibed
exit /b 0

:wraphost <config>
rem The host: its core once (namespace flv_host: core\host, core\hook, log and text), then a part per module in the module's own
rem namespace, seeing the core through core\host\all.h. The logic has its own instance of hook, log and text.
for %%f in (core\host\*.cpp core\hook.cpp core\log.cpp core\text.cpp) do (
  > "build\%1\wrap\flv_host_%%~nf.cpp" (
    echo #include "../../../core/pre.h"
    echo namespace flv_host {
    echo #include "%%~ff"
    echo }
  )
)
call :wrappart %1 flv_subtitles_host "modules\subtitles\src\host\*.cpp"
call :wrappart %1 flv_controller_host "modules\controller\src\host\*.cpp" FLV_SDL3
call :wrappart %1 flv_display_host "modules\display\src\*.cpp"
call :wrappart %1 flv_movies_host "modules\movies\src\host\*.cpp"
call :wrappart %1 flv_autopilot_host "modules\autopilot\src\host\*.cpp"
exit /b 0

:wrappart <config> <namespace> <sources> [<macro defined before pre.h: FLV_SDL3 = the SDL3 headers>]
for %%f in (%~3) do (
  > "build\%1\wrap\%2_%%~nf.cpp" (
    if not "%~4"=="" echo #define %~4 1
    echo #include "../../../core/pre.h"
    echo namespace flv_host {
    echo #include "host/all.h"
    echo }
    echo namespace %2 {
    echo using namespace flv_host;
    echo #include "host/part_log.h"
    echo #include "%%~ff"
    echo }
  )
)
exit /b 0

:link <config> <defines>
rem the version resource (core\flvibed.rc from core\version.h) goes into FLvibed.dll
rc /nologo /Icore /fo build\%1\obj\flvibed\flvibed.res core\flvibed.rc || exit /b 1
cl %CFLAGS% %SDL3_CFLAGS% %~2 /Fo:build\%1\obj\flvibed\ /Fd:build\%1\obj\flvibed\ core\flvibed.cpp core\loader.cpp core\settings_bus.cpp core\hud_bus.cpp core\fluf.cpp build\%1\wrap\*.cpp ^
   build\%1\obj\flvibed\flvibed.res /link %LFLAGS% /OUT:build\%1\FLvibed.dll /PDB:build\%1\FLvibed.pdb %LIBS% %SDL3_LIBS% || exit /b 1
exit /b 0

:wraplogic <config> <folder>
rem The logic, the same in dev and release: the core sources once, at global scope; each module in its namespace, with every
rem core header included at global scope first (core_all.h, generated: a header left out would land inside the namespace,
rem and an inline variable in it would be a second, silent copy: tools\build\core_once.py) and its own log channel.
> build\%1\%2\core_all.h (
  for %%f in (core\*.h core\game\*.h core\ui\*.h) do echo #include "%%~ff"
  for %%f in (core\game\screens\*.h core\game\choices\*.h) do echo #include "%%~ff"
)
call :wrapmodule %1 %2 flv_subtitles_impl "modules\subtitles\src\impl\*.cpp"
call :wrapmodule %1 %2 flv_controller_impl "modules\controller\src\impl\*.cpp"
call :wrapmodule %1 %2 flv_npc_impl "modules\npc\src\*.cpp"
call :wrapmodule %1 %2 flv_speedrun_impl "modules\speedrun\src\*.cpp"
call :wrapmodule %1 %2 flv_autopilot_impl "modules\autopilot\src\*.cpp"
call :wrapmodule %1 %2 flv_hud_impl "modules\hud\src\*.cpp"
call :wrapmodule %1 %2 flv_hud_impl "modules\hud\src\extras\*.cpp"
rem HUD 2's new backend (HUD2CORE, plan_050 units 2 and 5: its renderer, drawn in the game under `hud2 core 1`, h2_game.cpp)
call :wrapmodule %1 %2 flv_hud_impl "modules\hud\src\h2\*.cpp"
rem HUD 2's page framework (audit 70b): the runtime, then a folder per family; a family adds a page by adding files there (an empty
rem folder compiles nothing; a new family folder is found here, build.cmd is not edited). File names are unique across the module (tools\test\module_lint.py): each wrapper is named by its stem.
call :wrapmodule %1 %2 flv_hud_impl "modules\hud\src\pages\*.cpp"
for /d %%d in (modules\hud\src\pages\*) do call :wrapmodule %1 %2 flv_hud_impl "%%d\*.cpp"
call :wrapmodule %1 %2 flv_movies_impl "modules\movies\src\impl\*.cpp"
for %%f in (core\hook.cpp core\log.cpp core\text.cpp core\game\*.cpp core\ui\*.cpp core\logic\*.cpp) do (
  > "build\%1\%2\flv_core_%%~nf.cpp" (
    echo #include "../../../core/pre.h"
    echo #include "%%~ff"
  )
)
rem the screens' models, rules and actions (audit 70b 2.4: core\game\screens\, shared by both interfaces)
for %%f in (core\game\screens\*.cpp) do (
  > "build\%1\%2\flv_core_%%~nf.cpp" (
    echo #include "../../../core/pre.h"
    echo #include "%%~ff"
  )
)
exit /b 0

:wrapmodule <config> <folder> <namespace> <sources>
for %%f in (%~4) do (
  > "build\%1\%2\%3_%%~nf.cpp" (
    echo #include "../../../core/pre.h"
    echo #include "core_all.h"
    echo namespace %3 {
    echo #include "logic/module_log.h"
    echo #include "%%~ff"
    echo }
  )
)
exit /b 0

:logicdll
if exist build\dev\wraplogic rmdir /s /q build\dev\wraplogic
mkdir build\dev\wraplogic
if not exist build\dev\obj\FLvibedLogic\deps mkdir build\dev\obj\FLvibedLogic\deps
del /q build\dev\obj\FLvibedLogic\*.obj build\dev\obj\FLvibedLogic\deps\*.json 2>nul
call :wraplogic dev wraplogic
rem (each source's headers into deps\: implquick compiles again only what a saved file reaches)
cl %CFLAGS% /Fo:build\dev\obj\FLvibedLogic\ /Fd:build\dev\obj\FLvibedLogic\ /sourceDependencies build\dev\obj\FLvibedLogic\deps build\dev\wraplogic\*.cpp ^
   /link %LFLAGS% /OUT:build\dev\FLvibedLogic.dll /PDB:build\dev\FLvibedLogic.pdb %LIBS% || exit /b 1
exit /b 0

:badtoolset
echo.
echo BUILD REFUSED: MSVC %MSVC_PIN% is missing, or the toolset found no longer targets Windows 7 (found: "%VCToolsVersion%").
echo FLvibed is built with MSVC %MSVC_PIN% so that it keeps loading on Windows 7. In the Visual Studio Installer: Modify, Individual components,
echo "MSVC v143 - VS 2022 C++ x64/x86 build tools (v%MSVC_PIN%)". It installs beside the default toolset and changes nothing else.
exit /b 1
