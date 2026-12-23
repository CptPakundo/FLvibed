# Haptics: the mechanism

The haptics engine's internal reference: what it reads (section 3), the waveform stream (8), fault behaviour and cost (9), the tests and the probes owed (11). The design (the idea, the interim decisions, the effects, the mix, the pads' renderers, the trigger stances, the options: sections 1, 2, 4-7, 10) is `docs\design\controller_haptics.md`, same section numbers.

## 3. Signals: what the engine reads

Read once a frame, in tiers: every frame what an event hangs on; 30 Hz and 10 Hz for the rest. Nothing is read while the engine is closed (section 9). Standing: **game** seen in game, **data** game data, **dec** decompiled only, **new** a reader added here, unproven.

| Signal | Reader | Tier | Standing |
|---|---|---|---|
| Shield, hull | `ai::ReadSelf`, `space::ShieldOf` (as before) | frame | game |
| Hit point and kind | `hostcalls::g.PlayerHit` (`uihooks::PlayerHit`) | frame | game: a bump into Fort Bush reads kind 2, 9 m from the ship, sided |
| Shots | `space::PlayerWeapons()` `elapsed` falling, `ammo` dropping (memoised per frame, already read by others) | frame | game |
| Throttle, afterburner, engine kill | `fl::GetThrottle`, `hudinfo::AfterburnerOn`, `EngineKilled` | frame | game |
| Speed, orientation | `fl::PlayerKinematics` | frame | game |
| Gun power | `ai::Self::power` (`get_power_ratio`) | frame | dec |
| Thruster gauge | `hudinfo::ThrustGauge`, new: Common.dll `CShip::get_thrust_power_ratio` | 30 Hz | game: 1 to 0.02 over a 15.2 s burn, the burner ending there; unknown leaves the trigger at a fixed weight |
| Cruise charge, engaged | `flight::ReadModel` | 30 Hz | game |
| Cruise disrupted | `hudinfo::CruiseDisrupted` | 30 Hz | dec |
| Lane, jump, dock | `hudinfo::Lane`, `Jumping`, `Docking`; `space::PlayerControlExclusion` | 10 Hz | game; exclusion dec |
| Gate or hole | The target's class at the jump (`hudinfo::ClassName`) | once | dec; unknown plays the gate |
| Can the guns fire | `space::GunFireAt` at a far point ahead, codes 3, 4, 6, 7, 8 | 10 Hz | game for 6 and 7: no bolt leaves the ship from the cruise charge on, or on a lane, though the refire clock runs, so a locked gun's clock gets no grain |
| Missile at the player | `space::Missiles()` | 10 Hz | game |
| Mines, countermeasures | `space::PlayerMines`, `PlayerCountermeasures` drop | 30 Hz | game |
| Radiation | `exe::RadiationZone` | 10 Hz | dec, drives the game's own alert |
| Asteroid field, nebula | `space::FieldAt`, new: `[asteroids]` / `[nebula]` zones of the system file, the game's `InZones` | 10 Hz | game: read right at the centre of one of each in Li01 |
| Tractor | `hudinfo::TractorActive`, `LootInReach` | 10 Hz | game |
| Engine's own numbers | `rumble_atten_range`, `rumble_pitch_range`, `cruise_charge_time` of the mounted `[Engine]`, by `ini::Read`, parsed once | at a ship change | data; rows without a range take a default |

**No reader, so not built:** scripted weapon locks (no game state found; `FireResult` may or may not say); which side of the centreline a gun sits on, so guns are centred, not sided; the game's sound dispatch, so distance and attenuation are not taken from sounds, and gun signatures come from `refire_delay` and damage, not `one_shot_sound`.

## 8. Waveform

- **Where:** `modules\controller\src\host\hapticwave.cpp`, a thread of its own in the host (it outlives a logic reload); the synth is pure, `modules\controller\src\wave_synth.h`.
- **Feed:** the logic writes a `WaveFrame` a frame into one small block under a slim lock, the stream takes it once a buffer; the synth smooths towards it, so attacks stay near 1.5 ms.
- **Synth:** per grip a bed sine, a mass sine, a texture sine, a noise band, click bursts. Then a 20 Hz high-pass, no DC, and an energy limiter last (root of the energy over about 1 s capped at 0.18 of full scale, after hsll233's unverified limit: sustained signals are the risk, peaks are not).
- **Endpoint:** WASAPI shared, event-driven, its own session, by run-time look-up (`ole32`, `cfgmgr32`): the render endpoint whose `PKEY_Device_ContainerId` matches the pad's; where none does (Wine's device tree has no ContainerId), the one endpoint whose friendly name holds SDL's name of the pad or "DualSense" (`EndpointNameMatches`; two such is no match). `FLVIBED_WAVE_BYNAME=1` in the game's environment forces the name path on Windows to test it. The mix format is read at open: four channels, 48 kHz, a back pair (`WaveFormatOk`), else the stream refuses and says why. Back pair = the grips, front pair silent.
- **Fails closed:** no endpoint, wrong layout, a device error, no frames for 200 ms: silence and then motors, with the reason in the log and in `haptics status`.

The coils can be heard. The stream never opens in a background game or under `haptics_device` 0. **Wine / Proton (7 Nov 2026, the maintainer: feature parity):** it opens there too, by the name path above; the pad's speaker must offer four channels, the card profile Surround 4.0 of PipeWire or PulseAudio, which `flvibed-linux.sh haptics` (in the release zip; `tools\setup\linux\`) sets with pactl, as the Sound panel's Quadraphonic does on Windows. Unproven on Linux: no Linux machine here; the name path is proven on Windows only with the maintainer's pad (the card). Tests render into buffers: `tests\unit\wave_synth_test.cpp`.

## 9. Fault behaviour and cost

| Case | What happens |
|---|---|
| Unsupported pad | Two motors, or nothing: the renderer cannot ask for more |
| `SDL_SendGamepadEffect` fails | The stances stop for that pad, logged once; motors go on |
| WGI absent, SDL fails, two gamepads listed | XInput's two motors, logged once |
| Wave stream fails | Motors that frame |
| A fault in the logic, a hot reload | `haptics::Stop` from `PadFault` and `Shutdown`: motors 0, Off to both triggers, trigger motors 0 |
| The logic stops calling, the game hangs | The SDL thread's lease: nothing for 1 s, it sends Off and zeros by itself |
| The process dies | Firmware holds an effect (PadForge); the pad may stay stiff until reconnected. Unproven, P4, and stated on the card |
| The controller module off | Nothing runs. `controller = 0` installs no thread, no hook |
| Old host, new logic | Cannot meet: the loader refuses a logic built for another interface (`docs\design\modules.md` "Reload"); a host without the SDL backend leaves its pointers null, and the null checks keep two motors |

**Cost:** `Update` returns before reading anything while no pad is connected, the pad is not the device in use, or `rumble` and `trigger_effects` are both off: one branch. The engine's work is a few dozen float operations a frame; the readers are those already read by the HUD at the same tier or memoised. Motors send on change at most every 30 ms, stances on change, a thread only for the waveform (opt-in) and for SDL where it already runs. An Xbox player pays for SDL's thread (WGI output) only with `trigger_effects` on and an Xbox pad found, and that start is unmeasured.

**Windows 7:** nothing new is imported; `ole32`, `cfgmgr32` and WGI are looked up at run time, and `tools\build\win7_check.ps1` holds it. WGI fails there and the pad stays on two motors.

**Steam Input:** never required. A virtual pad gets motors, as any generic pad.

## 11. Tests

| What | How |
|---|---|
| Rules, table, mix, gates | `tests\unit\haptics_test.cpp` |
| Scenarios through every `Caps`: fight, cruise, lane, jump, gates, fault | `tests\unit\haptics_engine_test.cpp`, the recording renderer |
| Trigger bytes | The same, against Nielk1's encoding |
| Synth | `tests\unit\wave_synth_test.cpp`: bands, DC, energy, silence, a golden checksum |
| Routing | `tests\unit\pad_backend_test.cpp` |
| Readers and gates in game | `tests\game\haptics_game.ps1`, a virtual DualSense: gauge, locks, lane, fields, bump, Off at the pause, a window, the autopilot, focus and a reload, the lease (debug `haptics stall`); debug `haptics signals` prints every reader. A background game's SDL opens no real pad at all, and says so in the log |
| Device streams, no hardware | The SDL virtual pads (`sdlpad attach xbox|ps5`, `pad_backend` 1) record motors, trigger motors and effects; the sweep's `pad-haptics` passes |
| Feel | `tests\manual\haptics_owner_card.md`, the maintainer alone |

**Probes owed**, all attended (the maintainer's card's rows name them); not run on any pad: the Impulse route's WGI start, the stream.

| Id | What |
|---|---|
| P1 | The Elite by USB, dongle and Bluetooth: the four motors one by one through SDL's WGI driver (`haptics play`) |
| P2 | The same in game with input on XInput: focus, alt-tab, hot-plug, Steam running |
| P4 | The Edge: the trigger mode family (Nielk1's 0x2x), Off at each gate, what stays after the process is killed (firmware holds an effect: no timeout is documented) |
| P5, P5+ | The Edge's coils: a tone per channel, latency, with game audio and the session mute; the endpoint under a Stereo layout and Windows' Mono setting (motors must take over, `wave_why=` names the cause) |
| P6 | Xbox over Bluetooth by raw HID (report 0x03): not run by this build; motors only, said in the help |
| P7 | The Edge: a 20-500 Hz tone sweep per grip by feel: which bands read as mass and as texture |
| P8 | The Edge: the trigger Vibration byte sweep, noise per step, Feedback strength 8 against a firm pull, the stops at Long, Medium, Short |
| P9 | DualSense HID rumble: does `low` alone feel left, and how the firmware's emulation changes it |

**PlayStation pads over Bluetooth:** rumble, Adaptive Triggers, the light bar and sensors all need SDL's enhanced report mode, and the switch is one way: no return short of the pad going off is known (`SDL_hidapi_ps5.c`; feature reads switch it too), and DirectInput readers then see a frozen pad until it is turned off. FLvibed keeps SDL's `auto` (nothing switched until the first effect). The fix found, not built: at quit, turn the pad off through its own power-off feature report (0x08, state 2, 48 bytes with the CRC seeded 0x53) only if this session switched it; proven on Linux only (dualsensectl), a 10-minute card on the maintainer's Bluetooth radio; else Windows' disconnect IOCTL as DS4Windows does. Until then the maintainer's card says the pad stays in enhanced mode until turned off.
