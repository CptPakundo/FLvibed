# nets_reach.psd1 - which nets a change can reach (nets.ps1 -Changed). Seeded from the testing guide (the reach named per net) and
# audit 141_ (the gate's nets and times). Unit 152A, 17 Nov 2026.
#
# Nets:    name -> command, run from the lane. {I} becomes the instance of the group the net runs in.
# Groups:  the FULL gate as parallel groups (one game instance each), balanced by the nets' times (the base pages split by size, one in each
#          of two groups; the comments by each name give the times). Order inside a group is the run order (cheap, game-free nets first).
# Aliases: a rule may name an alias for several nets.
# Rules:   Globs (forward slashes, PowerShell -like, '*' crosses folders) -> Nets. A changed path takes the UNION of every rule it
#          matches; a path that matches no rule is UNMAPPED (fails closed: a new folder is never skipped): it stops the merge (lane.ps1
#          merge / train) and the subject run (-Changed -Verify) until its line is written (the interim merge rule of 22 Nov 2026,
#          tools\test\README.md section 3); only the wide set (-Changed alone, the bench takeover) still runs it as the full gate.
#          Nets = @() means "no net": a change that cannot reach the game (documents, tools of the Claude harness, subtitle authoring).
#          Not = @(globs): the rule skips a path one of these matches (a broad rule leaves the files narrower rules name to them).
#          SaveNames = $true: the rule's Nets apply only when the path's changed lines name a save (deploy.ps1 reads those files for that).
#          Verify = @(nets) (audit 292_ P3, 297_): the rule's SUBJECT nets, which the unit's verifier runs (nets.ps1 -Changed -Verify);
#          Nets stays the wide reach, which runs once per merge train (lane.ps1 train). No Verify = its Nets for both.
#          AddsOnly = '<regex>' with AddsNets = @(nets) (292_ P4): when the path's diff against the base removes no line and every added
#          line matches the regex, the rule reaches AddsNets instead of Nets (new symbols in core\flexe.h are used only by other changed
#          files, which carry their own reach); a changed or removed line, -Files (no diff) or an untracked file = Nets (fails closed).
# Complete (21 Nov 2026; 19 files caught up 18 Dec 2026): every tracked file matches a rule; tools\test\nets_reach_check.ps1 lists the ones that do not (exit 1). A new
#          file or folder gets its rule in the commit that adds it; an unmapped one stops its merge (above).
# Adding a net: put it in Nets and Groups, then name it in the rules whose files can reach it.
@{
    Nets = @{
        unit_tests   = 'tools\build\buildlock.ps1 test'
        unit_asan    = 'tools\build\buildlock.ps1 testasan'
        unit_ubsan   = 'tools\build\buildlock.ps1 testubsan'
        analyze      = 'tools\build\analyze_check.ps1'
        bench_level1 = 'tests\game\bench_level1.ps1 -NoBuild'
        bench_press  = 'tests\game\bench_press.ps1'
        decisions    = 'tests\game\bench_decisions.ps1'
        hud_modules  = 'tests\game\hud_modules.ps1 -Instance {I}'
        nn_pages     = 'tests\game\nn_pages.ps1 -Instance {I}'
        info_compare = 'tests\game\info_compare.ps1 -Instance {I}'
        pad_moves    = 'tests\game\pad_page_moves.ps1 -Instance {I}'
        dealer_focus = 'tests\game\dealer_focus.ps1 -Instance {I}'
        ship_buy_pad = 'tests\game\ship_buy_pad.ps1 -Instance {I} -Label gate'
        state_fixes  = 'tests\game\state_fixes.ps1 -Instance {I} -Row rs'
        base_4k      = 'tests\game\base_pages.ps1 -Mode check -Instance {I} -Sizes 3840x2160'
        base_hd      = 'tests\game\base_pages.ps1 -Mode check -Instance {I} -Sizes 1280x800'
        menu_pages   = 'tests\game\menu_pages.ps1 -Mode check -Instance {I}'
    }
    # Game nets that no gate group runs and a world carries, with the rows it can: those whose module set keeps the controller (the world's
    # channel) and that ask no intro movie. Run by `flbench world` (`net <k> <name> <out>`, tools\test\harness\world_net.ps1) alone; the
    # rule rows of tools\bench\rule_rows.tsv name them.
    WorldNets = @{
        autopilot_modules = 'tests\game\autopilot_modules.ps1 -Row off -Instance {I}'
        speedrun_modules  = 'tests\game\speedrun_modules.ps1 -Row pad -Instance {I}'
        target_keys       = 'tests\game\target_keys.ps1 -Row hud2,classic -Instance {I}'
        watchdog_modules  = 'tests\game\watchdog_modules.ps1 -Row pad -Instance {I}'
    }
    Groups = @(
        # balanced by the nets' times (audit 290_ W1, 291_; game-minutes of the 19 Nov gate, base_pages after 291_'s W3): until 21 Nov 2026 the
        # base pages stood alone (16.9, 16.5) and everything else ran in one group (37.6), the gate's clock. Now about 22.6 / 22.3 / 22.0.
        # A new net goes into the group that ends first by these times; one net per line (17 Nov 2026): two lanes adding a net insert lines
        # at different places and git merges them; the old single long line conflicted on every second addition.
        , @(
            'nn_pages'        # 3.5
            'info_compare'    # 3.5
            'base_4k'         # 15.6
        )
        , @(
            'ship_buy_pad'    # 8.4 (its time-judged holds ran beside the base walks before too: three games at once, as now)
            'base_hd'         # 13.9
        )
        , @(
            'unit_tests'      # the game-free nets first: 6.0 together
            'unit_asan'
            'unit_ubsan'
            'analyze'
            'bench_level1'    # 0.1
            'decisions'       # 0.7 (no game: the flight HUD's stored scenes drawn and judged against the decided rows)
            'bench_press'     # 0.9 (no game: the page rows pressed on the scene library)
            'hud_modules'     # 5.5
            'pad_moves'       # 1.0
            'dealer_focus'    # 1.1
            'state_fixes'     # 0.4
            'menu_pages'      # 3.2
        )
    )
    # VerifySwap (the interim merge rule's point 2, tools\test\README.md section 3, 22 Nov 2026): under -Changed -Verify each key's net
    # is run as its value's instead: the subject nets judge the pages at 1280x800 only, the second size on the bench. The wide set and
    # the full gate keep both sizes.
    VerifySwap = @{ base_4k = 'base_hd' }
    # Retired (the maintainer, 3 Dec 2026): net -> the reason, for a net this map no longer runs on purpose. A lane that deletes a net from
    # its Nets would otherwise stop at once (the base's map still names it: nets.ps1 "no command for"); a name listed here with a reason, and
    # gone from Nets, is left out of the reach instead. Any other missing net still stops. Empty here; the lane that retires a net adds its line.
    Retired = @{ classic = 'hung; HUD 2 replaces the classic HUD (maintainer 3 Dec)' }
    # NotPerChange (the owner, 27 Nov 2026: "Too many checks"; CONTRIBUTING.md section 7 "Test runs"): nets a subject run
    # (-Changed -Verify) leaves out, with where each runs instead. nets.ps1 reads this key from the map beside itself only (main's at
    # a merge), never from a lane's. The wide set (the bench takeover) keeps them.
    NotPerChange = @{
        unit_tests = 'lane.ps1 verify runs the unit tests once'
        unit_asan  = 'the release steps (CONTRIBUTING.md section 8)'
        unit_ubsan = 'the release steps (CONTRIBUTING.md section 8)'
        analyze    = 'the release steps (CONTRIBUTING.md section 8)'
        decisions  = 'lane.ps1 verify runs them on the bench it built, and no merge goes without them'
    }
    # Builds (audit 295_, 21 Nov 2026): the prebuilt build each script nets.ps1 runs starts from, for its preflight (stale, dirty, missing).
    # Key = the script as a net's command names it. Value = one or more of 'release', 'dev', 'bench' (build\<that>), each optionally
    # '<build> if <regex>' (only when the command's arguments match it), 'none' (it builds its own, or starts no build), or
    # 'refuse if <regex>' (that form reads a build no stamp describes). Read from the deploy calls, never from comments. EVERY tests\game\*.ps1
    # has a line (nets_selftest.ps1 fails on one without, or on a line for a script that is gone): add it with the commit that adds the
    # test or changes its deploy calls. A tests\ script without a line is refused; any other script (a lane's scratch or capture script)
    # without one runs only with -AllowDirty, as a run that does not count.
    Builds = @{
        'tools\build\buildlock.ps1'      = 'none'                                  # builds what it is asked for
        'tools\build\analyze_check.ps1'  = 'refuse if -NoBuild'                    # builds analyze itself; -NoBuild reads build\analyze\analyze.log (no stamp)
        'tests\game\bench_level1.ps1'   = 'bench if -NoBuild'                     # :39-40 builds the bench itself unless -NoBuild
        'tests\game\hud_modules.ps1'    = @('release', 'dev if -Row\b.*\breload') # every row deploys -NoBuild -Release; the reload row (not a default row) -NoBuild dev
        'tests\game\nn_pages.ps1'       = 'release'
        'tests\game\info_compare.ps1'   = 'release'
        'tests\game\pad_page_moves.ps1' = 'release'
        'tests\game\dealer_focus.ps1'   = 'release'
        'tests\game\ship_buy_pad.ps1'   = 'release'
        'tests\game\state_fixes.ps1'    = 'release'
        'tests\game\base_pages.ps1'     = 'release'
        'tests\game\menu_pages.ps1'     = 'release'
        'tests\game\mp_pages.ps1'       = 'release'
        'tests\game\launch_check.ps1'   = 'release if -NoBuild'                   # :21-23 deploy -Release builds its own unless -NoBuild
        'tests\game\route_eta.ps1'      = 'dev if ^(?!.*-NoStart)'                # :59 deploy -NoBuild (dev), skipped with -NoStart
        'tests\game\lane_rings.ps1'     = 'dev if ^(?!.*-NoStart)'                # :169 the same form (GitHub 96)
        'tests\game\dock_sites.ps1'     = 'dev if ^(?!.*-NoStart)'                # :153 the same form (GitHub 96)
        'tests\game\dock_cruise_probe.ps1' = 'dev'                                # :31 deploy -NoBuild (dev), always (GitHub 96)
        'tests\game\dock_queue.ps1'     = 'release if ^(?!.*-NoStart)'            # :22 deploy -Release -NoBuild, skipped with -NoStart (GitHub 96)
        'tests\game\haptics_game.ps1'   = 'dev if ^(?!.*-NoStart)'                # :45 the same form
        # (the end of a run copies the dev build back into the instance: deploy -NoBuild -NoStart without -Release; the reload row starts it)
        'tests\game\autopilot_modules.ps1' = @('release', 'dev')                  # :27, :69 release; :87 -NoBuild -NoStart (dev)
        'tests\game\movie_modules.ps1'  = @('release', 'dev')                     # :24-46 release; :58 the reload row, :83 dev
        'tests\game\new_player.ps1'     = 'none'                                  # deploy -Fresh: starts what the run put into the instance
        'tests\game\scene_take.ps1'     = 'none'                                  # dot-sourced by base_pages / nn_pages (their builds are theirs): no deploy, no build
        'tests\game\bench_hot.ps1'      = 'bench'                                 # :28 runs build\bench\flbench.exe (-Full: its server then builds the bench anew)
        'tests\game\bench_keep.ps1'     = 'bench'                                 # :13 runs build\bench\flbench.exe
        'tests\game\bench_parity.ps1'   = 'bench'                                 # :17 runs build\bench\flbench.exe
        'tests\game\bench_press.ps1'    = 'bench'                                 # :19 runs build\bench\flbench.exe serve (no game)
        'tests\game\bench_decisions.ps1' = 'bench'                                # runs build\bench\flbench.exe core --decisions (no game)
        'tests\game\bench_nofocus.ps1'  = 'bench'                                 # :19 runs build\bench\flbench.exe (no game)
        'tests\game\bench_store.ps1'    = 'bench'                                 # :15 runs build\bench\flbench.exe store (no game)
        'tests\game\bench_prove_tree.ps1' = 'bench'                               # :12 runs build\bench\flbench.exe prove --tree-test (no game)
        'tests\game\bench_prove_tree_child.ps1' = 'none'                          # run by flbench prove --tree-test: no build
        'tests\game\modules_nothing.ps1' = 'release'                              # loads build\release\FLvibed.dll itself (:7)
        # every deploy call -NoBuild -Release (read 21 Nov 2026)
        'tests\game\ap_groups.ps1'      = 'release'
        'tests\game\ap_under_window.ps1' = 'release'
        'tests\game\bench_record.ps1'   = 'release'
        'tests\game\dealers_probe.ps1'  = 'release'
        'tests\game\dock_far.ps1'       = 'release'
        'tests\game\docked_text.ps1'    = 'release'
        'tests\game\fault_giveback.ps1' = 'release'
        'tests\game\hud2_devref.ps1'    = 'release'
        'tests\game\hud2_worldspeed_probe.ps1' = 'release'
        'tests\game\final_buy.ps1'      = 'release'
        'tests\game\formation_control.ps1' = 'release'
        'tests\game\godmode_damage.ps1' = 'release'
        'tests\game\gyro_roll.ps1'     = 'release'
        'tests\game\input_owner.ps1'    = 'release'
        'tests\game\invincible_floor.ps1' = 'release'
        'tests\game\loot_full.ps1'      = 'release'
        'tests\game\menu_rows.ps1'      = 'release'
        'tests\game\mod_rows.ps1'       = 'release'
        'tests\game\mp_modules.ps1'     = 'release'
        'tests\game\npc_icons.ps1'      = 'release'
        'tests\game\pad_fallback.ps1'   = 'release'
        'tests\game\pad_toggles.ps1'    = 'release'
        'tests\game\page_modules.ps1'   = 'release'
        'tests\game\page_no_controller.ps1' = 'release'
        'tests\game\pixels.ps1'         = 'release'
        'tests\game\speedrun_modules.ps1' = 'release'
        'tests\game\strafe_release.ps1' = 'release'
        'tests\game\target_keys.ps1'    = 'release'
        'tests\game\throttle_after_launch.ps1' = 'release'
        'tests\game\watchdog_modules.ps1' = 'release'
        'tests\game\win7_speed.ps1'     = 'release'
        'tests\game\window_modules.ps1' = 'release'
        'tests\game\window_prompts.ps1' = 'release'
        'tests\game\worldstep_probe.ps1' = 'release'
    }
    Aliases = @{
        base_pages = @('base_4k', 'base_hd')
        all        = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'bench_level1', 'decisions', 'bench_press', 'hud_modules', 'nn_pages', 'info_compare',
                       'pad_moves', 'dealer_focus', 'ship_buy_pad', 'state_fixes', 'menu_pages', 'base_4k', 'base_hd')
        pages      = @('nn_pages', 'info_compare', 'pad_moves', 'dealer_focus', 'ship_buy_pad', 'state_fixes', 'base_4k', 'base_hd')
        # the page nets that run HUD 2 (audit 290_ W2, 291_): pages without the three that walk the game's own windows on the classic HUD
        # (ship_buy_pad, dealer_focus, state_fixes -Row rs: hud_style 0 before any window opens, ship_buy_pad.ps1:902, dealer_focus.ps1:45,
        # state_fixes.ps1:86). On the classic HUD no HUD 2 code runs and its views answer empty (core\ui\hud_door.h:3-7; hud_modules' classic row
        # counts the calls: 0), so a file only HUD 2 runs cannot reach them; what HUD 2 does in their games before the switch (the docked room
        # after a load, the switch's Leave) base_pages, nn_pages and hud_modules' dealer row do too. A file the controller includes keeps `pages`
        # (bench_press: the HUD 2 pages' own input pressed on their recorded scenes, no game: tests\game\bench_press.ps1)
        pages_hud2 = @('nn_pages', 'info_compare', 'pad_moves', 'base_4k', 'base_hd', 'bench_press')
        # what flies: the C++ nets, the bench's replay of the flight frames, the HUD module rows (flight + docked; its classic row
        # keeps the classic HUD free of HUD 2 code) and the NeuroNet pages (also walked in space)
        flight     = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'bench_level1', 'hud_modules', 'nn_pages')
        # every net that starts a game (deploy)
        game       = @('hud_modules', 'nn_pages', 'info_compare', 'pad_moves', 'dealer_focus', 'ship_buy_pad', 'state_fixes', 'menu_pages',
                       'base_4k', 'base_hd')
    }
    Rules = @(
        # no game can be reached
        # (exact doc locations only: a glob must never match a file a test, build or tool reads - docs\ holds legs_reference.tsv,
        # UI_SPEC.json; research\experience\base_pages\baseline.txt is read by base_pages; tools\test\decision_baseline.txt by the unit tests. Any doubt = unmapped = full gate)
        # deploy.ps1 reads the CLAUDE.md files (depth 2: root, modules\*, subtitles\review), docs\game\missions\*.md and docs\STATE.md for
        # save names: those match the SaveNames rule below (every net when a change adds or removes a save name), not this one. Every
        # other document is nothing to run ('docs/*.md' crosses folders, so the save-name docs are its Not); a data file a tool or test
        # reads has its own rule
        @{ Globs = @('docs/*.md', 'modules/*/docs/*.md', 'modules/*/README.md', 'CHANGELOG.md', 'README.md', 'CONTRIBUTING.md', 'AGENTS.md', 'research/README.md', 'tools/lean.ps1',
                     'tools/test/README.md', 'tools/test/research.md', 'tools/build/spec_page.py', 'docs/spec/*', 'docs/data/spec/*',
                     'LICENSES/*', 'tools/ai/*', '.gitignore', '.gitattributes');
           Not = @('tools/ai/CLAUDE.md', 'docs/game/missions/*', 'docs/STATE.md'); Nets = @() }
        # the carried-defaults check reads docs\data\SETTINGS.md (tests\unit\settings_test.cpp:220): the unit nets (review 289_ item 2)
        @{ Globs = @('docs/data/SETTINGS.md'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }
        # the unit tests and the design bench are game-free; C++ the unit build compiles also runs under AddressSanitizer (unit_asan) and
        # clang's UndefinedBehaviorSanitizer (unit_ubsan), and C++ the DLL compiles goes through the /analyze ratchet (analyze); a C++
        # path no rule names is the full gate, which has all three
        @{ Globs = @('tools/build/ubsan/*'); Nets = @('unit_ubsan') }
        @{ Globs = @('tests/unit/*_test.cpp', 'tests/unit/main.cpp', 'tests/unit/test.h', 'tests/unit/h2_layout_fixture.h','tests/unit/modes/*', 'tests/unit/fixtures/*', 'tests/fingerprints/*', 'tests/unit/sources.d/*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }
        # (B6, audit 337_: bench_hot / bench_keep / bench_parity are the bench's own checks, run by their author: bench_hot saves a
        # core source for a moment, bench_keep edits a copy of the tree; no net runs them)
        # (tools/setup: host-free sources both the bench and the installer build, FL Mod Manager's state reader first)
        @{ Globs = @('tools/bench/*', 'tools/setup/*', 'tests/unit/bench/*', 'tests/game/bench_level1.ps1', 'tests/game/bench_record.ps1', 'tests/game/bench_hot.ps1', 'tests/game/bench_keep.ps1', 'tests/game/bench_parity.ps1', 'tests/game/bench_nofocus.ps1', 'tests/game/bench_prove_tree.ps1', 'tests/game/bench_prove_tree_child.ps1', 'tests/game/bench_store.ps1'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'bench_level1') }
        # the press drive (bench takeover unit 11): flbench press and the page redraw it judges with, its net
        @{ Globs = @('tools/bench/plugins/*', 'tests/game/bench_press.ps1'); Nets = @('bench_press') }
        @{ Globs = @('tools/build/analyze_check.ps1', 'tools/build/analyze_baseline.txt'); Nets = @('analyze') }
        # the speedrun split detector's pure rules: the unit build's replay of the 14 legs (tests\unit\livesplit_replay_test.cpp, its
        # fixtures under tests/unit/fixtures/*) is their net; no gate net plays speedrun mode. livesplit.cpp (the game reads) stays unmapped
        @{ Globs = @('modules/speedrun/src/split_rules.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # the holographic reticle's look resolver: pure, called in game only with hud_arch 1, a test verb (its header is in every module's core_all.h,
        # its source in the logic's link: the /analyze ratchet); its offline run over an install's DATA is the tool, no game
        @{ Globs = @('core/game/screens/reticle_look.*', 'tools/research/reticle_looks.cpp'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # a look picture's pattern as shapes (the arch's traced motifs): pure, run by the resolver above on its worker; drawn only with
        # a dress, which the game has no way to take yet (the bench's --dress): its unit test traces known and bad pictures
        @{ Globs = @('core/game/screens/motif_trace.*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # the threat sphere's ship outline (audit 284_ S4): pure, nothing in the game calls it yet; its offline run is the tool
        @{ Globs = @('core/game/shipshape.*', 'tools/research/ship_shapes.cpp'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # the holographic reticle's arch builder: pure, in the logic's link, built in game only with hud_arch 1, a test verb (its test sweeps
        # every screen, arch size and value)
        @{ Globs = @('modules/hud/src/reticle_view.*', 'modules/hud/src/reticle_geometry.h', 'modules/hud/src/reticle_model.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # the arch's dress (the data and its strict reader): read only by the bench's --dress (the game takes none yet); its unit test
        # reads good and bad dresses and draws them
        @{ Globs = @('modules/hud/src/arch_dress.h', 'modules/hud/src/arch_dress_read.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'bench_level1') }
        # the facts PX4's first panels read: the form the old frame's records hold them in (hud2_state_io.h)
        @{ Globs = @('modules/hud/src/px4_model.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # HUD 2's new model from the game side's facts (plan_050 units 6, 11, 12; who is talking): the fills, run in game by the TEST ONLY
        # `hud2 model` and each flight frame (h2_lbfill.h and h2_talkfill.h: h2_reads.cpp alone compiles them, so the analysis is their check)
        @{ Globs = @('modules/hud/src/h2_gamefill.h', 'modules/hud/src/h2_gamefin.*', 'modules/hud/src/h2_lbfill.h', 'modules/hud/src/h2_talkfill.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # the top left and the edges' facts and the threats' from the game (plan_050 unit 10): pure like the fill above
        @{ Globs = @('modules/hud/src/h2_edgesfill.h', 'modules/hud/src/h2_threatsfill.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # what the new flight HUD's pictures are made of, on top of these files' own rules: its drawing, the looks and the typefaces it
        # ships, the stored scenes, the fight made ahead (its letters are held to the scenes') and the bench that draws and judges them
        # (the kit and the fonts under it are core's: every net)
        @{ Globs = @('modules/hud/src/h2/*', 'modules/hud/src/h2_ahead.h','modules/hud/data/looks/*', 'modules/hud/data/typefaces/*', 'tests/unit/fixtures/hud2core/*', 'tools/bench/*',
                     'tests/game/bench_decisions.ps1'); Nets = @('decisions') }
        # HUD2CORE (plan_050 unit 2): the new HUD 2 backend, a folder of its own; the DLL compiles it since unit 5
        # (bench_level1 replays the old HUD's recordings: it draws nothing of this)
        @{ Globs = @('modules/hud/src/h2/*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }
        # its game side (plan_050 unit 5): the device back end and the frame's layers for it (pure, a fake device's unit test), the
        # game adapter: the unit tests and the analysis. The one net that meets it
        # (hud_modules, its lead crosses' row: they go and come back) looks at no picture of it; held worlds do (flbench world). With it the
        # frame made off the game's thread (h2_making), the fight made ahead, the speaker's head and the navigation line's facts (h2_navread)
        @{ Globs = @('core/game/render_blocks.*', 'modules/hud/src/h2_navread.*', 'modules/hud/src/h2_blocks.h', 'modules/hud/src/h2_washblocks.h', 'modules/hud/src/h2_game.*',
                     'modules/hud/src/h2_making.*', 'modules/hud/src/h2_ahead.h', 'modules/hud/src/h2_head.*', 'modules/hud/src/h2_chatfeed.*', 'modules/hud/src/h2_manfill.*', 'modules/hud/src/h2_pics.*', 'modules/hud/src/h2_picread.h', 'modules/hud/src/h2_housetype.*',
                     'modules/hud/src/h2_livecells.*', 'modules/hud/src/h2_subsfill.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # the shipped house typefaces (data the game loads, h2_housetype.cpp): the unit test reads every file
        @{ Globs = @('modules/hud/data/typefaces/*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }
        # the flight HUD's shipped looks (the same: h2_game.cpp Looks): the unit tests' sources hold their readers
        @{ Globs = @('modules/hud/data/tutorial.tsv'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }   # (the tutorial boxes' words: tests\unit\tutorial_test.cpp)
        @{ Globs = @('modules/hud/data/looks/*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }
        # HUD 2's objective banner, the pure half (U-D plan D7, unit S1): nothing in the game calls it yet (its draw is unit S4's)
        @{ Globs = @('modules/hud/src/hud2_banner.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # the holographic reticle's facts (read by hud2.cpp / hud2_data.cpp in flight, the arch builder): the flight nets (main's rule of
        # 049445ab, dropped by cc30996f while these files were not on main yet)
        @{ Globs = @('core/game/screens/reticle_screen.*', 'core/game/screens/reticle_rules.h', 'core/game/screens/reticle_model.h'); Nets = @('flight') }
        # the threat sphere's facts (read by hud2.cpp / hud2_data.cpp in flight, beside the reticle's): the flight nets, as the reticle's facts
        @{ Globs = @('core/game/screens/threat_screen.*', 'core/game/screens/threat_rules.h', 'core/game/screens/threat_model.h'); Nets = @('flight') }
        # another mod's windows and alerts (read by HUD 2 in flight and by its pages and menus; PanelsOf is unit-tested: modwindows_test.cpp)
        @{ Globs = @('core/game/screens/modwindows.*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'flight', 'pages') }
        # flight HUD layout and drawing (the game-free core): unit tests + the offline bench replay of the recorded frames
        @{ Globs = @('modules/hud/src/hud2_frame.*', 'modules/hud/src/hud2_parts.cpp', 'modules/hud/src/hud2_click_draw.cpp', 'modules/hud/src/hud2_layout.h',
                     'modules/hud/src/hud2_preset.h', 'modules/hud/src/hud2_impl.h', 'modules/hud/src/hud2_lint.h', 'modules/hud/src/hud2_sim.h', 'modules/hud/src/hud2_simfill.h',
                     'modules/hud/src/hud2_target.*', 'modules/hud/src/hud2_bars.h', 'modules/hud/src/hud2_cue.*', 'modules/hud/src/hud2_notice.h',
                     'core/ui/hud2_roots.h', 'modules/hud/src/hud2_record.*', 'modules/hud/src/hud2_state_io.h', 'core/ui/keycap_name.h',
                     'modules/hud/src/holo_kit.h', 'modules/hud/src/holo_fx.h', 'core/game/alefx.h', 'core/fields.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'bench_level1') }
        @{ Globs = @('modules/hud/src/keycap_name.h'); Nets = @() }   # (moved to core/ui with the key map's reader: likewise)
        @{ Globs = @('modules/hud/src/hud2_roots.h'); Nets = @() }   # (moved to core/ui on 22 Dec 2026, the rule above: its old path stays mapped, to no net, in the diff that moves it)
        # the docked pages: NeuroNet and dealers (the unit build's pages sweep, tests\unit\pages_sweep_test.cpp, draws every view with
        # skinkit and the screens' models; its baseline tests\unit\layout_sweep_baseline.txt). The models by name: a new *_model.h (a menu
        # screen's, say) is unmapped = the full gate until its rule says where it runs (review 289_ item 6). skinkit, skinchip, chiplook
        # and navmap_layout.h are drawn outside the pages too: their own rules below. HUD 2 runs these, never the classic HUD: pages_hud2.
        # The models are included only by HUD 2's pages and the screens' readers (checked 21 Nov 2026, 291_), but offer_model.h is also the
        # controller's (padbases.cpp:35, on the classic HUD too): its own rule keeps `pages`
        @{ Globs = @('modules/hud/src/pages/*', 'modules/hud/src/basepage.*', 'modules/hud/src/nnpage*', 'modules/hud/src/nnstrip.*', 'modules/hud/src/nnstrip_view.*',
                     'core/game/screens/board_model.h', 'core/game/screens/compare_model.h', 'core/game/screens/inventory_model.h', 'core/game/screens/market_model.h',
                     'core/game/screens/mlog_model.h', 'core/game/screens/nnhelp_model.h', 'core/game/screens/places_model.h',
                     'core/game/screens/prices_model.h', 'core/game/screens/repair_model.h', 'core/game/screens/shiptrade_model.h', 'core/game/screens/status_model.h',
                     'core/game/screens/model_fields.h', 'core/fields.h',   # (the models' field lists and pins, audit 296_)
                     'tests/unit/layout_sweep_baseline.txt',
                     # HUD 2's own docked windows (the dealers' page, its camera, room, cart, words; drawn only docked, under HUD 2): the pages' nets
                     'modules/hud/src/h2_dock.*', 'modules/hud/src/h2_dock?*.*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2') }
        # HUD 2's menus and what stands over a flight (the scan, the trade, the questions): the pages' nets and the menus'
        @{ Globs = @('modules/hud/src/h2_menu*', 'modules/hud/src/h2_ask*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2', 'menu_pages') }
        # the bindings screen over the options page (docked, in the menus, in flight: hud2.cpp asks it each frame, hud2_entry.cpp closes it as the
        # module goes) and a list's position bar under the mouse (its lists, the menus' and the docked pages'): the menus' nets and the module's rows
        @{ Globs = @('modules/hud/src/binds_screen.*', 'modules/hud/src/h2_listbar.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2', 'menu_pages', 'hud_modules') }
        # the pad's on-screen keyboard as HUD 2 draws it: in flight, docked and in the menus
        @{ Globs = @('modules/hud/src/h2_letters.*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2', 'menu_pages', 'hud_modules') }
        # the main menu's title, a save's words and the characters' reader: read by HUD 2's menus, its questions and the bindings screen alone
        @{ Globs = @('modules/hud/src/h2_fronttitle.*', 'modules/hud/src/h2_savetext.*', 'core/game/screens/mpchars_screen.*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2', 'menu_pages') }
        # the own ship drawn while docked (h2_livecells.cpp alone includes it)
        @{ Globs = @('modules/hud/src/h2_shipcopy.*'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2') }
        @{ Globs = @('core/game/screens/offer_model.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages') }
        # (how the game's question boxes are answered: HUD 2's box and the pad on the game's own)
        @{ Globs = @('core/game/screens/question_rules.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2', 'menu_pages') }
        # hud_modules' dealer row drives the commodity page and reads basepage's "HUD 2 left over a page" event and the basepage verb
        # (tests\game\hud_modules.ps1:147-174, basepage.cpp:181-188; review 289_ item 5)
        @{ Globs = @('modules/hud/src/basepage.*', 'modules/hud/src/pages/dealers/market_page.*'); Nets = @('hud_modules') }
        # the menu screens (audit 176_: pause, saves, front load, options + keymap, main menu, the dialogs): their recorded baseline
        @{ Globs = @('core/game/screens/dialog_*', 'modules/hud/src/skinmenu.*', 'modules/hud/src/skinlists.*', 'core/ui/options_page.*',
                     'modules/controller/src/impl/padmenus.*', 'core/game/screens/pause_*', 'core/game/screens/saves_*', 'core/game/screens/front_*', 'core/game/screens/options_*',
                     'core/game/screens/mpsession_*', 'modules/hud/src/pages/mp/*',   # (the multiplayer screens, audit 185_ U1: also tests\game\mp_pages.ps1 by name, below)
                     'core/game/screens/prefs_*', 'core/game/screens/keymap_*', 'modules/hud/src/pages/menus/*'); Nets = @('all')   # (every net, as when they were unmapped: options_page and padmenus reach other screens too; naming them only adds menu_pages' reason)
           # (the subject: the menus' recorded baseline, and pad_moves as the witness that starts, walks the main menu and the load screen and docks: 292_ P3)
           Verify = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'menu_pages', 'pad_moves') }
        # the game's text size (audit 266_): the font files' reader and the writer that scales the game's fonts. Every window's text
        # (docked pages, dealers, menus, LOG / INFO, the save lists) and windowtext's layout rest on them, so every net, as when unmapped;
        # naming them only records why
        @{ Globs = @('core/game/fontscale.h', 'modules/hud/src/extras/gametext.cpp'); Nets = @('all') }
        # the nets' own scripts reach the net they are
        @{ Globs = @('tests/game/menu_pages.ps1'); Nets = @('menu_pages') }
        # the multiplayer screens' net (audit 185_) needs the local server on the multiplayer home instance 21 (one at a time: UDP 2302 is
        # shared), so no gate group runs it; it is run by name: tools\test\nets.ps1 -Run "tests\game\mp_pages.ps1 -Mode check -Instance 21"
        @{ Globs = @('tests/game/mp_pages.ps1'); Nets = @() }
        @{ Globs = @('tests/game/nn_pages.ps1'); Nets = @('nn_pages') }
        @{ Globs = @('tests/game/base_pages.ps1'); Nets = @('base_pages') }
        @{ Globs = @('tests/game/scene_take.ps1'); Nets = @('base_pages', 'nn_pages') }   # (the two walks' scene takes, audit 306_)
        @{ Globs = @('tests/game/classic_frames.ps1'); Nets = @() }   # (retired 3 Dec 2026, see Retired: the deleted script's path stays mapped, to no net, in the diff that removes it)
        @{ Globs = @('tests/game/info_compare.ps1'); Nets = @('info_compare') }
        @{ Globs = @('tests/game/hud_modules.ps1'); Nets = @('hud_modules') }
        @{ Globs = @('tests/game/pad_page_moves.ps1'); Nets = @('pad_moves') }
        @{ Globs = @('tests/game/dealer_focus.ps1'); Nets = @('dealer_focus') }
        @{ Globs = @('tests/game/ship_buy_pad.ps1'); Nets = @('ship_buy_pad') }
        @{ Globs = @('tests/game/state_fixes.ps1'); Nets = @('state_fixes') }
        # the release step's new-player net (tests\game\new_player.ps1): it needs the packaged zip, which no gate builds, so it is not a gate
        # net; it runs after tools\build\package.ps1 (tools\test\README.md section 3). The front page check is a tool with no game.
        @{ Globs = @('tests/game/new_player.ps1', 'tools/build/readme_check.py', 'tests/game/final_buy.ps1'); Nets = @() }
        # the HUD sizes pass (a design tool its author runs on a HUD design change, with its data; no net runs it, no game or bench code
        # reads the data). What it measures is drawn by the files the rule of `decisions` names: that net judges Small, Normal and Large too
        # (scenes.tsv), at two screens and against the decided rows; the share of the screen and its drift are this pass's alone
        @{ Globs = @('tests/game/hud_sizes_pass.py', 'docs/data/hud_sizes.tsv'); Nets = @() }
        # the gate's own tools: their own self-tests, no game
        @{ Globs = @('tools/test/nets.ps1', 'tools/test/nets_selftest.ps1', 'tools/test/nets_reach.psd1', 'tools/test/lane.ps1', 'tools/test/train_selftest.ps1', 'tools/test/instance_guard_selftest.ps1', 'tools/test/smoke.ps1', 'tools/test/quietprof.ps1'); Nets = @() }
        # the release tools' version comparison (compat_version.ps1 -Check is its own test; package.ps1 runs it): no game
        @{ Globs = @('tools/build/compat_version.ps1', 'tools/build/compat_table.ps1', 'tools/build/package.ps1'); Nets = @() }

        # ---- the complete map (21 Nov 2026, tools\test\nets_reach_check.ps1 lists every tracked file no rule matches: keep it at zero) ----
        # Everything the DLL is built from outside the narrower rules above: the core (frame, hooks, loader, host, logic, UI kit, the
        # game layer) runs in every mode and screen; the other modules' code and data run in game in every net's states. Every net.
        # (Not: the files narrower rules name; a rule that matched them too would widen them, since a path takes the union.)
        @{ Globs = @('core/*'); Not = @('core/game/screens/*', 'core/game/alefx.h', 'core/fields.h', 'core/flexe.h', 'core/clock.h', 'core/game/render_blocks.*'); Nets = @('all') }
        # the one clock (bench v2 unit B2 step 1, audit 321_): every net, like the rest of core, since its first caller (the UI trace,
        # core\game\uitrace.cpp, B1, 22 Nov 2026; tools\test\clock_lint.py WIDEN)
        @{ Globs = @('core/clock.h'); Nets = @('all') }
        # the address table and the build script: every net, unless the diff only adds lines of the forms below (292_ P4). core\flexe.h:
        # an added symbol (X(...) lines, their signature strings, comments) is resolved at every start but used only by the changed files
        # that name it, which carry their own reach (an unresolved symbol refuses its users only: core\hook.cpp ResolveAll); the unit build
        # and /analyze compile the table. build.cmd: added comment and blank lines only (an added command or flag can change any build)
        # (AddsTable, the verifier of 297_: an added line inside an existing entry's continued signature passed the line test and changed
        # that symbol; the parsed table must keep every old entry as it was. build.cmd: `rem` lines without % ^ & | < > ( ) only - `::`
        # before a block's ")" and a `rem %~z` abort cmd, a `^` at the end swallows the next command)
        @{ Globs = @('core/flexe.h'); Nets = @('all'); AddsNets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze'); AddsTable = $true
           AddsOnly = '^\s*(X\(\w+,\s*(Code|Data),.*|"[0-9A-F? ]*"\s*(\)\s*(/\*.*\*/)?)?\s*\\?|/\*.*\*/\s*\\?|//.*|\\?)\s*$' }
        @{ Globs = @('build.cmd'); Nets = @('all'); AddsNets = @(); AddsOnly = '^\s*(rem(\s[^%^&|<>()]*)?)?$' }
        @{ Globs = @('modules/autopilot/*', 'modules/controller/*', 'modules/display/*', 'modules/movies/*', 'modules/npc/*', 'modules/speedrun/*',
                     'modules/subtitles/*'); Not = @('modules/*/docs/*', 'modules/*/CLAUDE.md', 'modules/*/README.md', 'modules/subtitles/tools/*', 'modules/speedrun/src/*'); Nets = @('all') }
        # the speedrun module's game side (292_ P4): no gate net plays speedrun mode, but its Frame runs every frame of every net with the
        # controller (speedrun_module.cpp Frame: livesplit::Update, runtimer::Update): the unit nets, /analyze, the witness that starts,
        # walks the menus and docks (pad_moves) and the net that flies and docks with the modules (hud_modules). split_rules.h: its own rule
        @{ Globs = @('modules/speedrun/src/*'); Not = @('modules/speedrun/src/split_rules.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pad_moves', 'hud_modules') }
        # the build and the harness every game net drives through (deploy, buildlock, fldata, flctl and the tools they call by name; gatepool:
        # the pool's leases, which deploy and fldata read)
        # tools\build\buildlock.ps1 (22 Nov 2026, the driver's decision, audit 333_ W1): it picks the lock's name, runs build.cmd with the target
        # unchanged and writes the build stamp; the built bytes come from build.cmd and the sources (shown for the fresh clone's and the unit
        # builds' own locks: the dev and release DLLs the same with and without the change, link stamps and __DATE__ / __TIME__ masked;
        # 333_ W1). Every unit, sanitizer and /analyze build runs through it, so a slip in it fails those: they are its subject nets. The
        # wide set (the bench takeover's train) keeps every net.
        # tools\build\buildinfo.ps1 (27 Nov 2026): buildlock.ps1's stamp writer, moved out of it so flbench prove reads the same check; the
        # same subject nets
        @{ Globs = @('tools/build/buildlock.ps1', 'tools/build/buildinfo.ps1'); Nets = @('all'); Verify = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze') }
        # tools\build\benchinc.ps1 (9 Dec 2026): which of the bench's objects are built again: the nets that run the bench.
        # tools\build\logic_quick.ps1: the same for a running world's logic (build.cmd implquick); no net starts from that build
        @{ Globs = @('tools/build/benchinc.ps1'); Nets = @('bench_level1', 'bench_press', 'decisions') }
        @{ Globs = @('tools/build/logic_quick.ps1'); Nets = @() }
        @{ Globs = @('tools/test/deploy.ps1', 'tools/test/nogames.ps1', 'tools/test/fldata.ps1', 'tools/test/gatepool.ps1', 'tools/test/harness/*', 'tools/build/sdl3/*', 'tools/build/win7_check.ps1',
                     'tools/build/win7_exports.tsv', 'tools/build/win7_imports.tsv', 'tools/build/mk3db.py', 'tools/test/flexitwatch.ps1', 'tools/test/flshots.ps1', 'tools/build/fingerprint.ps1',
                     'tools/build/settings_table.ps1', 'tools/build/core_once.py', 'tools/test/flsheet.ps1',
                     'tools/test/mkfixture.js', 'tools/test/mkmodfixtures.ps1', 'docs/data/scene_saves.tsv',
                     'tools/test/flhash.ps1', 'tools/test/flmarket.js', 'tools/test/flsave.js',
                     'tests/game/docked_text.ps1', 'tests/game/window_prompts.ps1', 'tests/game/pixels.ps1', 'tests/game/pixels_compare.py', 'tests/game/formation_control.ps1',
                     'tests/game/route_eta.ps1'); Nets = @('all')   # (the tests\ scripts here: called by name from ship_buy_pad / the harness)
           Not = @('tools/test/harness/flbench.ps1', 'tools/test/harness/flcrawl.ps1', 'tools/test/harness/flfights.ps1', 'tools/test/harness/flmachine_selftest.ps1', 'tools/test/harness/flrace.ps1',
                   'tools/test/harness/flsweep.ps1', 'tools/test/harness/make-testsaves.ps1', 'tools/test/harness/mkships.py', 'tools/test/harness/missions/*.ps1', 'tools/test/harness/mousegain/*') }
        # harness files no gate net, deploy, fldata, buildlock or anything they load names (the closure by file name from the 10 gate
        # nets' scripts, checked 21 Nov 2026, audit 297_ / 292_ P4 (c)): the leg, sweep, crawl, race and fight runners, the mission
        # scripts, the mouse-gain probe. A .ps1 among them still reaches every game start through deploy.ps1's parse of every
        # tools\*.ps1 (a syntax slip refuses every deploy): the witness pad_moves; the Python and text files: no net
        @{ Globs = @('tools/test/harness/flbench.ps1', 'tools/test/harness/flcrawl.ps1', 'tools/test/harness/flfights.ps1', 'tools/test/harness/flmachine_selftest.ps1', 'tools/test/harness/flrace.ps1',
                     'tools/test/harness/flsweep.ps1', 'tools/test/harness/make-testsaves.ps1', 'tools/test/harness/missions/*.ps1', 'tools/test/harness/mousegain/*.ps1'); Nets = @('pad_moves') }
        @{ Globs = @('tools/test/harness/mkships.py', 'tools/test/harness/mousegain/*'); Not = @('tools/test/harness/mousegain/*.ps1'); Nets = @() }
        # deploy.ps1 keeps every save a tools\test\harness\**\*.ps1 names out of SAVE\overflow (its "Never a save the repository names"; the move
        # is live: 268 saves > 240, 21 Nov 2026): a change to a harness script that adds or removes a save name reaches every net, whatever
        # the narrow rules above say (SaveC706, base_pages' jettison fixture, is named among deploy's sources only in flsweep / flfights:
        # the verifier of 297_). The union with the rules above: no save name = their nets only
        @{ Globs = @('tools/test/harness/*.ps1'); SaveNames = $true; Nets = @('all') }
        # data files a net or its tools may read, kept wide on purpose (the verifier's fail-open regressions, 17 Nov 2026): UI_SPEC.json
        # generates core\ui_meta.h, legs_reference.tsv is read by the leg harness, chatter_grammar.tsv by the subtitles
        @{ Globs = @('docs/data/UI_SPEC.json', 'docs/data/legs_reference.tsv', 'docs/data/chatter_grammar.tsv'); Nets = @('all') }
        # files deploy.ps1 reads only for the save names it keeps out of SAVE\overflow (deploy.ps1 "Never a save the repository names"):
        # every net when the change adds or removes a save name, else no net (SaveNames: nets.ps1 reads the diff; -Files = every net)
        # (deploy scans every CLAUDE.md to depth 2: tools\ai\CLAUDE.md is one if it ever lands)
        # ('*/CLAUDE.md': any CLAUDE.md, a new one at any depth too - deploy reads them to depth 2; a deeper one only over-reaches)
        @{ Globs = @('CLAUDE.md', '*/CLAUDE.md', 'docs/game/missions/*.md', 'docs/STATE.md'); SaveNames = $true; Nets = @('all') }
        # the docked pages' screens (core\game\screens: reads and actions of the dealers, boards, NeuroNet pages, INFO; included only by the
        # page code, basepage.cpp, nnpage*, the probes): as the pages rule above. The shared and menu ones (action.h, dialog_, missionbox_
        # (coreframe, uiskin), mpchat_ (menu.cpp), text_ (menus, the on-screen keyboard)) are every net. places_screen and screen_rules.h
        # are also included by the multiplayer chat (mpchat_*): no gate net plays multiplayer; tests\game\mp_pages.ps1 by name covers that
        @{ Globs = @('core/game/screens/board_screen.*', 'core/game/screens/compare_screen.*', 'core/game/screens/inventory_screen.*',
                     'core/game/screens/fit_*', 'core/game/screens/jettison_rules.h', 'core/game/screens/levelgate.h', 'core/game/screens/market_screen.*', 'core/game/screens/mlog_screen.*',
                     'core/game/screens/mount_*', 'core/game/screens/nnhelp_*', 'core/game/screens/offer_screen.*', 'core/game/screens/parked.*',
                     'core/game/screens/places_screen.*', 'core/game/screens/prices_*', 'core/game/screens/repair_screen.*', 'core/game/screens/screen_rules.h',
                     'core/game/screens/shiptrade_screen.*', 'core/game/screens/slot_order.h', 'core/game/screens/status_*', 'core/game/screens/final_rules.h');
           Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages') }
        @{ Globs = @('core/game/screens/action.h', 'core/game/screens/dialog_*', 'core/game/screens/missionbox_*', 'core/game/screens/mpchat_*',
                     'core/game/screens/tutorial_*', 'core/game/screens/unbroken.h', 'core/game/gamekeys.*', 'core/ui/hudspot.h', 'modules/hud/src/h2_where.*',
                     'core/game/screens/text_*'); Nets = @('all') }
        # read by core's own frame and menu code too (coreframe.cpp, menu.cpp, menus_probe.cpp, modwindows.cpp), by the controller and by HUD 2 in every state
        @{ Globs = @('core/game/screens/maker.*', 'core/game/screens/mpservers_screen.*', 'core/game/screens/savelist.*', 'core/game/screens/trade_screen.*',
                     'core/game/screens/trade_test.cpp'); Nets = @('all') }
        # HUD 2's entry, model and the game windows' skin: they run in flight, docked and in the menus (hud2_entry registers every view with
        # the door, hudvis decides which game windows show in every state, uiskin / uistrip / windowtext / skinover / skinload skin the game's
        # own windows, the load screen and the cursor; skin_rules.h is the menus' skin too; h2_reads.* is hud2.cpp's own code in a file of
        # its own, its reach kept): every net
        @{ Globs = @('modules/hud/src/hud2.*', 'modules/hud/src/hud2_command.*', 'modules/hud/src/hud2_measure.h', 'modules/hud/src/h2_playerink.h', 'modules/hud/src/h2_reads.*', 'modules/hud/src/hud2_data.*', 'modules/hud/src/hud2_simfill.h', 'modules/hud/src/hud2_entry.*', 'modules/hud/src/hud2_click.*',
                     'modules/hud/src/hud_module.cpp', 'modules/hud/src/hudhost.h', 'modules/hud/src/hudvis.*', 'modules/hud/src/hudparts_off.h', 'modules/hud/src/uiskin.*', 'modules/hud/src/uistrip.*',
                     'modules/hud/src/windowtext.*', 'modules/hud/src/skinover.*', 'modules/hud/src/skinload.*', 'modules/hud/src/skin_rules.h',
                     'modules/hud/src/extras/extras.*', 'modules/hud/src/extras/gametext.h', 'modules/hud/src/chatline.*',
                     'modules/hud/src/skinkit.*'); Nets = @('all')   # (skinkit: the main menu's chips, skinmenu.cpp:255-260, and the load screen, skinload.cpp:134: review 289_ item 1)
           # (the subject: HUD 2 in flight and docked (hud_modules), its pages at the first size (base_4k, nn_pages) and the menus' skin (menu_pages): 292_ P3)
           Verify = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'base_4k', 'nn_pages', 'menu_pages', 'hud_modules') }
        # flight-only parts of HUD 2: the comm window, the reticle and shield cues, the NPC icons, the arch's looks worker
        @{ Globs = @('modules/hud/src/hud2_comm.*', 'modules/hud/src/h2_chatfeed.*','modules/hud/src/extras/reticlecue.*',
                     'modules/hud/src/extras/shieldcue.*', 'modules/hud/src/npcicons*', 'modules/hud/src/archlook.*',
                     'modules/hud/src/installfiles.h'); Nets = @('flight') }   # (installfiles.h: the files npcicons and archlook read)
        # the layout sweep's checker: only tests\unit\hud2_sweep_test.cpp includes it
        @{ Globs = @('modules/hud/src/hud2_sweep.h'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }
        # the nav map (NeuroNet MAP, docked and in space; its panel zone in flight) and the parts it draws with (navskin.cpp draws the
        # map's chips with skinchip, navmap_scene.cpp includes chiplook, navmap_layout.h is in every map header): flight and the page nets
        @{ Globs = @('modules/hud/src/navmap_labels.h', 'modules/hud/src/navmap_scene.*', 'modules/hud/src/navmap_record.*', 'modules/hud/src/navnew.*', 'modules/hud/src/navskin.*',
                     'modules/hud/src/mapcells*', 'modules/hud/src/skinchip.*', 'modules/hud/src/chiplook.*', 'modules/hud/src/navmap_layout.h'); Nets = @('flight', 'pages') }
        # the pages' parts: the 3D model slot (dealers) and its probe verb (HUD 2's only: nothing outside
        # modules\hud includes them, 291_): pages_hud2. (offershell.*, the older offer's shell, is gone since 22 Dec 2026: a deleted
        # file's path stays mapped, with every net it had)
        @{ Globs = @('modules/hud/src/modelslot*', 'modules/hud/src/modelprobe.*', 'modules/hud/src/offershell.*');
           Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'analyze', 'pages_hud2') }
        # unit-build only: the tests' stubs and fixtures, the baselines the unit tests read
        @{ Globs = @('tests/unit/space_stub.*', 'tests/unit/situation_fixture.h', 'tests/unit/navline_write.h', 'tests/unit/universe_legacy.cpp', 'tools/test/decision_baseline.txt',
                     'tools/test/framerate_marks.tsv'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan') }
        # the bench's ratchets (tools\bench\bench.cpp names docs\data\ratchets.tsv)
        @{ Globs = @('docs/data/ratchets.tsv'); Nets = @('unit_tests', 'unit_asan', 'unit_ubsan', 'bench_level1') }
        # the recorded baselines of the page nets
        @{ Globs = @('research/experience/base_pages/*'); Nets = @('base_pages') }
        @{ Globs = @('research/experience/menu_pages/*'); Nets = @('menu_pages') }
        # in-game tests no gate net runs or calls (each is run by name; tests\game\modules_nothing.ps1 by the sweep), their cards and data
        @{ Globs = @('tests/game/ap_groups.ps1', 'tests/game/ap_under_window.ps1', 'tests/manual/apostrophe_game.md', 'tests/game/autopilot_modules.ps1', 'tests/unit/datasets.tsv',
                     'tests/game/dealers_probe.ps1', 'tests/game/fit_checkout.py', 'tests/game/dock_far.ps1', 'tests/game/godmode_damage.ps1', 'tests/manual/dock_skip_game.md', 'tests/game/fault_giveback.ps1', 'tests/game/gyro_roll.ps1', 'tests/game/haptics_game.ps1',
                     'tests/manual/haptics_owner_card.md', 'tests/game/hud040/*', 'tests/game/hud2_devref.ps1', 'tests/game/hud2_worldspeed_probe.ps1', 'tests/game/input_owner.ps1', 'tests/game/invincible_floor.ps1', 'tests/game/launch_check.ps1',
                     'tests/game/loot_full.ps1', 'tests/manual/loot_full_game.md', 'tests/game/menu_rows.ps1', 'tests/game/mod_rows.ps1', 'tests/game/modules_nothing.ps1',
                     'tests/game/movie_modules.ps1', 'tests/game/mp_modules.ps1', 'tests/game/npc_icons.ps1', 'tests/game/pad_fallback.ps1', 'tests/game/pad_toggles.ps1',
                     'tests/game/page_modules.ps1', 'tests/game/page_no_controller.ps1', 'tests/manual/ship_buy_pad_game.md', 'tests/game/speedrun_modules.ps1',
                     'tests/game/strafe_release.ps1', 'tests/game/target_keys.ps1', 'tests/game/throttle_after_launch.ps1', 'tests/game/watchdog_modules.ps1', 'tests/game/win7_speed.ps1',
                     'tests/game/window_modules.ps1', 'tests/game/worldstep_probe.ps1'); Nets = @() }
        # issue 96's arrival-time recorders and probes (run by name; the countdown's model is judged offline by tests\unit\arrival_replay_test.cpp)
        @{ Globs = @('tests/game/lane_rings.ps1', 'tests/game/dock_sites.ps1', 'tests/game/dock_cruise_probe.ps1', 'tests/game/dock_queue.ps1'); Nets = @() }
        # outside the DLL and every gate net: the FLHook plugin and the multiplayer test server (mp_pages, run by name), the installer and
        # its tools, the subtitle authoring (it publishes into modules\subtitles\data, which is every net), the living spec, the
        # disassembler's tools, the research and history pages, images, the speedrun's LiveSplit files, the unattended runs' records
        @{ Globs = @('server/*', 'tools/test/mptest/*', 'tools/test/padprobe/*', 'tools/setup/*', 'tools/build/sigtool/*', 'tools/research/spawnsim/*', 'tools/research/ghidra/*', 'tools/build/logo/*',
                     'tools/test/fixtures/*', 'subtitles/review/*', 'modules/subtitles/tools/*',
                     'docs/data/images/*', 'docs/data/livesplit/*', '.github/*', '.clang-format', 'research/experience/legs/*');
           Not = @('subtitles/review/CLAUDE.md'); Nets = @() }
        # documents and data tables no build, gate net or harness step reads (module_map.tsv / hud_zones.tsv: module_lint.py, lane.ps1;
        # checkpoints.tsv: the generator tool; the rest: release, research and report tools)
        @{ Globs = @('docs/data/module_map.tsv', 'docs/compatibility.tsv', 'docs/data/HDE_OPTIONS.tsv', 'docs/data/PLUGIN_SCREENS.tsv', 'docs/data/checkpoints.tsv',
                     'docs/data/legs_notes.tsv', 'docs/data/splits_reference.tsv', 'docs/data/test_budget.tsv', 'docs/data/rem_freelancer_map.tsv', 'tools/README.md', 'tools/test/hud_zones.tsv',
                     'tools/test/clock_reads.tsv', 'tools/test/wait_marks.tsv', 'tools/tooling_ledger.tsv'); Nets = @() }   # (the clock and wait lints' baselines: lane.ps1 verify runs the lints; the tooling ledger: lane.ps1 merge and the lanewatch hook read it)
        # tools no build, gate net or harness step calls (checked 21 Nov 2026 by name against build.cmd, deploy / buildlock / fldata, the
        # harness and every gate net's script): offline analysis, lint, release, backup, research and video tools
        @{ Globs = @('tools/research/aledump.js', 'tools/build/backup.ps1', 'tools/test/changes.py', 'tools/build/checkpoints_gen.py', 'tools/test/comment_lint.py',
                     'tools/build/crashsym.ps1', 'tools/build/crashsym_selftest.ps1', 'tools/build/buildinfo_selftest.ps1', 'tools/test/data_sweep.ps1', 'tools/test/decision_check.ps1', 'tools/test/digest.py', 'tools/research/dis.ps1',
                     'tools/research/docindex.py', 'tools/build/docrefs.py', 'tools/test/drift_check.ps1', 'tools/test/drift_selftest.ps1', 'tools/research/dump-resources.ps1', 'tools/build/export_check.ps1', 'tools/build/same_code.py',
                     'tools/test/flcheckin.ps1', 'tools/test/flfreeze.ps1', 'tools/test/fltest.ps1', 'tools/build/format.ps1',
                     'tools/test/framerate_lint.py', 'tools/setup/hde_options.ps1', 'tools/research/hitfx.js',
                     'tools/setup/install-hde.ps1', 'tools/research/kbgen.ps1', 'tools/test/lane_selftest.ps1', 'tools/test/launchcheck.ps1',
                     'tools/test/map_lines.py', 'tools/test/map_paths.py', 'tools/test/module_lint.py', 'tools/test/move_check.py', 'tools/test/path_check.py', 'tools/build/private_check.py', 'tools/build/privacy_allow.tsv',
                     'tools/test/prune_evidence.ps1', 'tools/test/reach.py', 'tools/test/reader_fixtures.py', 'tools/research/research_check.ps1', 'tools/test/resolver_check.py',
                     'tools/test/runbook-coverage.ps1',
                     'tools/test/test_lint.ps1', 'tools/test/testcov.ps1', 'tools/research/ui_meta.py', 'tools/research/utf-list.ps1', 'tools/test/nets_reach_check.ps1',
                     'tools/test/flexitwatch_selftest.ps1', 'tools/test/nogames_selftest.ps1', 'tools/test/clock_lint.py', 'tools/test/wait_lint.py',
                     # (called only by the leg harness and the sweep, flleg.ps1:137-180, flsweep.ps1:28, flfights.ps1, which no gate net runs: review 289_)
                     'tools/research/splits.py', 'tools/research/legtable.js', 'tools/research/vidsheet.ps1', 'tools/test/flbenchhist.ps1', 'tools/research/travel_report.py', 'tools/research/flmeta.js', 'tools/build/zip_package.py',
                     # (the core's coverage, U12c: coverage.ps1 builds its own library and reads the list; no gate net runs it)
                     'tools/build/coverage.ps1', 'tools/build/coverage_skip.lst'); Nets = @() }
    )
}
