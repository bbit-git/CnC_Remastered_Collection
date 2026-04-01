# RA Skirmish Mode — SDL3 Port Notes

## Architecture

The remastered code added multiplayer infrastructure (GlyphX DLL interface) that doesn't
exist in the SDL3 port. Skirmish mode bridges the gap between single-player (GAME_NORMAL)
and full multiplayer (GAME_GLYPHX_MULTIPLAYER).

### Key differences from GAME_NORMAL:
- `Session.Type = GAME_SKIRMISH`
- Player assigned to `HOUSE_MULTI1` (not campaign houses like HOUSE_GREECE)
- `ActLike` set via `Init_Data()` to the user's chosen faction (e.g. HOUSE_USSR)
- AI opponents created by `Assign_Houses()` using `Session.Options.AIPlayers`
- Visibility uses per-player masks (`IsMappedByPlayerMask`) instead of global `IsMapped`

### Key differences from GAME_GLYPHX_MULTIPLAYER:
- No DLL client to pre-populate `Session.Players` with AI entries
- `MPlayerIsHuman[]`, `MPlayerTeamIDs[]`, `MPlayerStartLocations[]` not initialized
- Only 1 entry in `Session.Players` (human player)
- Must use original `Assign_Houses()`, not `GlyphX_Assign_Houses()`

## Fixes Applied

### 1. Crash: NULL PlayerPtr (scenario.cpp)
`GlyphX_Assign_Houses()` expected all players (human + AI) in `Session.Players`.
SDL3 skirmish only has 1 entry. Switched to original `Assign_Houses()` which creates
AI players from `Session.Options.AIPlayers`.

### 2. Abort Mission Button (ra_stubs.cpp)
`Surrender_Dialog()` was stubbed to return 0 (always "no"). Implemented via
`WWMessageBox().Process()` with inverted return value (WWMessageBox returns 0 for
first button, Surrender_Dialog expects 1 for "yes").

### 3. Sidebar Rendering — Draw Order (sidebar.cpp)
`SidebarClass::Draw_It` fills the entire sidebar area with BLACK, then draws sidebar
shapes. But `PowerClass::Draw_It` (which chains to `RadarClass::Draw_It`) was called
BEFORE the fill — so radar and power bar pixels were immediately overwritten.

Fix: Call `DisplayClass::Draw_It` directly first, then do sidebar fill+shapes, then
call `PowerClass::Draw_It` with `RadarClass::SkipParentDraw=true` to avoid double
`DisplayClass::Draw_It` invocation.

### 4. Hi-Res Rendering Guards
Many rendering functions use `#ifdef WIN32` to select hi-res (640x400) vs lo-res
(320x200) code paths. The SDL3 port runs at RESFACTOR=2 but without WIN32 defined.
Changed to `#if defined(WIN32) || RESFACTOR >= 2` in:

| File | What |
|------|------|
| radar.cpp | RadIWidth/RadIHeight (72→146/130), RadOffX/RadOffY, border rect |
| power.cpp | Second shape frame, power/drain height scaling |
| tab.cpp | Tab shape frame indices, credits tab, timer tab, highlight |
| credits.cpp | Position offset, text rendering (was //PG disabled) |

### 5. Radar Activation (radar.cpp)
`Radar_Activate(3)` (called when activation animation completes) set `IsRadarActive=true`
but never called `Zoom_Mode()` to compute `BaseX`/`BaseY`/`RadarCellWidth`/`RadarCellHeight`.
Result: radar pixels plotted at wrong positions or not at all.

### 6. Cell Visibility (cell.cpp)
`Set_Mapped()` / `Set_Visible()` only synced the legacy `IsMapped`/`IsVisible` single-bit
flags for `GAME_NORMAL`. The radar renderer checks these legacy bits. In skirmish, all
cells appeared unmapped (black) on radar.

### 7. PlayerPtr Corruption (logic.cpp)
`HouseClass::AI` calls `Logic_Switch_Player_Context(this)` which changes `PlayerPtr` for
each house during AI processing. After the loop in `LogicClass::AI`, `PlayerPtr` was left
pointing to the last house processed (typically an AI house with Power=0, no credits).

This broke `PowerClass::AI` (reads `PlayerPtr->Power`), `CreditClass` (reads
`PlayerPtr->Credits`), and potentially other systems.

Fix: Save/restore `PlayerPtr` around the house AI loop.

### 8. Audio: Is_Speaking() (audio.cpp)
`SpeechBuffer` is `void*[2]`. `Is_Speaking()` passed `SpeechBuffer` (the array address,
`&SpeechBuffer[0]`) to `Is_Sample_Playing()`, which compares against the buffer pointer
stored by `Play_Sample()` (`SpeechBuffer[_index]`). These never matched, so `Is_Speaking()`
always returned false — the game never waited for speech to finish.

### 9. Audio: SDL3 Drain (sdl3_audio.cpp)
Channels were reset (`active=false`, `sample_ptr=nullptr`) as soon as all PCM data was
mixed into the SDL stream. But the stream has ~100ms of buffered audio still playing.
`is_pointer_playing()` returned false prematurely. Added `drain_frames` counter to keep
channels active until the stream buffer plays out.

## Skirmish Dialog (ra_stubs.cpp)

`Com_Scenario_Dialog()` — full skirmish setup dialog with:
- Player name, house/faction selection
- Scenario list from MISSIONS.PKT
- Unit count, tech level, credits, AI player count gauges
- Options checklist (bases, ore, crates, shroud)
- Difficulty slider

Layout uses `d_border=15*RESFACTOR` for Dialog_Box border clearance (border graphics
are ~14px wide at RESFACTOR=2). Original code used `d_margin=5` which overlapped.
