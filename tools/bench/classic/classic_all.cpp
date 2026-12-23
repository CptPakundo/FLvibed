// The classic-HUD drawer's sources in one translation unit, included at the end of tools\bench\bench.cpp (so the bench's
// build line in build.cmd stays as it is: a new source there is a build input every gate net reaches).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d9.h>
#include <wincodec.h> // (framestore.cpp: the frames' PNG codec)

#include "nofocus.h" // the drawers' hidden device window: never the foreground (audit 348_)
#include "capture.cpp"
#include "classic.cpp"
#include "drawer.cpp"
#include "drawer8.cpp"
#include "model.cpp"
#include "text.cpp"
#include "text_verb.cpp"
#include "rich.cpp"       // (after text.cpp: its ini reader, Clip1D, TextCmd, AddQuad)
#include "rich_verb.cpp"  // (after text_verb.cpp: its TArg, TextL2)
#include "frame_verb.cpp" // (after rich_verb.cpp: the rich text box drawn natively - ReadRichLog, BoxOf, Rp8TextureLimit)
#include "hud2_native.cpp" // (after classic.cpp: it uses its argument and device helpers)
#include "layout.cpp"      // (audit 326_ E4: after text.cpp, its DacomLoads)
#include "../../setup/flmm_state.cpp" // (FL Mod Manager's state: host-free, shared with tools\setup\setup.cpp)
#include "runtime.cpp"     // (what of an install is in operation when its game runs: the plugins' routes, FLPatch, settings)
#include "install.cpp"     // (after text.cpp and rich.cpp: their ini reader and rich styles)
#include "framestore.cpp"  // (the frames as PNG, the store's size cap and expiry; its helpers' names stay its own)

#include "gpuchain8.cpp"   // (after drawer8.cpp: its device helpers; core\game\render_state.cpp in it)
#include "grabgpu8.cpp"    // (after gpuchain8.cpp: its device, report and compare; core\game\render_copy.cpp in it)
#include "lumgpu8.cpp"     // (after grabgpu8.cpp: its states, quad and texture; h2_wash.h's NavyK and washnavy.h)
#include "headgpu8.cpp"    // (after lumgpu8.cpp: its test picture; core\game\render_picture.cpp in it)
