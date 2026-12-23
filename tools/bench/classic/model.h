// The native builder of the classic HUD's art (audit 326_ unit C1; 328_): the chosen install's interface model files (UTF
// .cmp / .3db), their meshes in the install's .vms libraries, their materials, textures and material animations, turned into
// drawer commands (cmd.h) for a control placed as a control record says. Nothing of HD Edition is assumed: every file comes
// from the install folder given; what a file lacks or an unknown kind is named and refused (fail closed), never guessed.
// The fixed-function states each material kind sets: Shading.dll's bind tables as the decomp reads them
// (research\repos\Freelancer-Decomp\src\Shading\Material.cpp: GBindTable_06ed14a4 / 06ed1514 and the DcDt / DcDtOcOt render
// state tables), checked against the game's own calls draw by draw (classic\capture.*: the level-2 check). The interface
// pass's own context states (depth off, culling off, alpha test, ambient) are the UiPass table below: measured in the
// reference capture, to be traced to rp8.dll and the pass once the disassembler holds them (unit P0).
#pragma once
#include "cmd.h"
#include "texfmt.h"
#include "../../../core/game/meshdata.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace classic
{
struct VMesh // one VMeshData of a .vms library
{
    struct Mesh
    {
        u32 material = 0;
        u16 startVertex = 0, endVertex = 0, refIndices = 0;
        u32 firstIndex = 0; // the running index start (the sum of the meshes before it)
    };
    u32 fvf = 0, stride = 0;
    std::vector<Mesh> meshes;
    std::vector<u16> idx;
    std::vector<u8> verts;
};

struct MatAnim // MaterialAnim\<name>: MACount, MAFlags, MADeltas (duration, then four rates per frame)
{
    u32 flags = 0;
    std::vector<std::array<float, 5>> deltas;
    bool keys = false; // MAKeys present (not read yet)
};

struct MatDef
{
    std::string name, type, dt;
    bool hasDc = false, hasOc = false;
    float dc[3] = {1, 1, 1}, oc = 1;
    u32 dtFlags = 0;
    // its material animation: in a session (Install::sessionMats) the one its class bound by the material's name in the
    // session's animation library (LoadSession / LoadSessionLog, model.cpp AnimBinder), which may be another file's; a model's
    // own definition (Model::materials) holds its own file's MaterialAnim of that name
    const MatAnim* anim = nullptr;
};

struct PartDef
{
    std::string name;      // the part's object name (Root for the root)
    int index = 0;         // Cmpnd\<part>\Index: the draw order
    // the joints from the root's child down to this part as the engine holds them (FTransform: the file's 3 x 3 for column
    // vectors, then the origin): BuildDraws composes them onto the root's world as EngBase does (EngineWorld)
    std::vector<std::array<float, 12>> chain;
    bool hasRef = false;
    shipshape::MeshRef ref{};
};

struct Model
{
    std::string file;
    std::vector<PartDef> parts; // by Index
    std::map<u32, MatDef> materials;                      // by the model CRC of the name
    std::map<std::string, std::shared_ptr<Texture>> textures; // by lower-case name
    std::map<std::string, MatAnim> anims;                 // by lower-case name
    std::string problem;                                  // what the builder cannot draw of it yet (its libraries still load)
};

// The install: its folder (the one holding EXE\ and DATA\) and the .vms libraries found under DATA (indexed by the model CRC
// of each VMeshLibrary entry's name)
struct Install
{
    std::string root;
    std::map<u32, VMesh> vmeshes;
    std::map<std::string, std::shared_ptr<Model>> models;
    // the session's global libraries (Shading's material and texture libraries are one per game, keyed by name): each name
    // as the first model that defined it in the session's load order (LoadSession)
    std::map<u32, std::pair<MatDef, std::shared_ptr<Model>>> sessionMats;
    std::map<std::string, std::shared_ptr<Texture>> sessionTex;
    // the textures the game's SwappedMaterial (0x42D4F0) set at run time: lower-case material name -> (texture name, the
    // file it loads from, relative to DATA); from library.txt's `swap` lines up to the frame (LoadSessionLog)
    std::map<std::string, std::pair<std::string, std::string>> swaps;
    // the model files the 3D views' wire read (LoadWirePart), by lower-case DATA-relative path: every VWireData leaf (its path,
    // its bytes) and every VMeshData by the model CRC of its VMeshLibrary name; `read` false: the file did not read
    struct WireFile
    {
        bool read = false;
        std::vector<std::pair<std::string, std::vector<u8>>> wires;
        std::map<u32, std::vector<u8>> vmesh;
    };
    std::map<std::string, WireFile> wireFiles;
    std::string error;
};
bool OpenInstall(const std::string& root, Install& out);
// The session's libraries from the models the game loaded, in its order (a capture's loads.txt); a file that does not load
// is named in `report` and skipped (its names stay unresolved, so a draw that needs one fails closed). The animations as
// LoadSessionLog binds them, each file's names its group; deletions not known (none replayed)
void LoadSession(Install& in, const std::vector<std::string>& order, std::string& report);
// The session's material library as the game held it at a frame, from a capture's library.txt (flmptest_classicref.h: every
// load_library and DeleteGroup of Shading's material library, with the model file being loaded): replays Shading's own rule
// (audit 328_ C1b, Ghidra 0x6ECC890 / 0x6ECCCF0): a name already held keeps its definition and its count grows by one per
// group; a new name is made with count 1, plus one with a group; DeleteGroup lowers each member by one when above 1 and, at
// 1 or below, lowers it once more and erases it. Lines after "frame <n>" are not applied. A load of a file the log could not
// name is reported (its names unknown). `swap` lines (a SwappedMaterial's texture, the latest per material) fill in.swaps.
// The session's animation library beside it (model.cpp AnimBinder): a file's MaterialAnims stored by name with its load,
// erased with its group; each load's group (held names included) bound again by name, as each material's class binds.
// False when the log has no load at all.
bool LoadSessionLog(Install& in, const std::string& logPath, int frame, std::string& report);
// A model by the path the game gave its loader (relative to DATA), loaded once
std::shared_ptr<Model> LoadModel(Install& in, const std::string& rel, std::string& error);
// The material a mesh of `model` draws with, by the name's CRC (the mesh's material), for BuildDraws and the material clocks
// alike: the session's definition (Install::sessionMats, its animation bound in the session), else the model's own; the model
// that defined it in `owner`. Null when neither holds the name.
const MatDef* ResolveMaterial(const Install& in, const Model& model, u32 crc, const Model** owner = nullptr);
// The materials (name CRCs) the model's parts' meshes take, in draw order, each once (a mesh beyond its library is left to
// BuildDraws to refuse)
std::vector<u32> MaterialsOf(const Install& in, const Model& model);

// The install's render-state defaults (ReadInstallStates below)
struct InstallStates
{
    std::map<int, u32> rs;   // render states the ini overrides
    u32 stage0Mip = 0;
    std::vector<texfmt::MapRule> materialMap; // dacom.ini [MaterialMap] in the order listed (texfmt::RemapType)
    std::string how;
};

// How to place one control's model: the record's 3 x 3 (m, rows) and position (the control's +0xA8), the material animations'
// clock per animation name (seconds into the cycle; absent = 0), the screen, and the camera's projection.
struct Placement
{
    float m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, pos[3] = {};
    std::map<std::string, float> animTime;
    // the mesh holder's colour (the control's +0x94 .. +0xA4: the holder +0x80's +0x14 .. +0x24), its engine instances' user
    // data: a HUDIconMaterial's ambient (the first four) and diffuse alpha (the fifth); other classes do not read it
    float tint[5] = {1, 1, 1, 1, 1};
    std::array<float, 16> proj{};
    int w = 0, h = 0;
    u32 vp[4] = {0, 0, 0, 0}; // a viewport of the control's own (x, y, w, h; 0 = the whole screen)
    std::string tag;
    const InstallStates* states = nullptr; // the install's defaults (required)
};
// The interface pass's render states every model draw starts from (model.cpp kUiPass: what the reference capture's model draws
// hold apart from their material's); the GL layer's draws in the pass start from them too
const std::map<int, u32>& UiPassStates();
// The model's draws in the game's order (parts by Index, meshes in order). False with `error` naming what is missing.
bool BuildDraws(Install& in, const Model& model, const Placement& at, std::vector<DrawCmd>& out, std::string& error);

// The interface camera's projection from the install: [WinCamera] fovx of DATA\cameras.ini (half of it the angle the camera
// takes), fitted to the screen's ratio as jflp.dll does when the install loads it (dacom.ini [Libraries]; adoxa's jflp.c
// calc_fovx), else as vanilla 1.1 (no fit); near 0.1, far 1000 (0x59D5A0, docs\game\README.md UI camera).
bool InterfaceProjection(const std::string& root, int w, int h, std::array<float, 16>& proj, std::string& how);
// rp8.dll's perspective from the UI camera's vertical half-angle (its +0x9C, degrees) and ratio (+0xA0), bit for bit; its clip
// planes the UI camera's (0.1, 1000) unless given (a 3D view's camera: its +0xA4 / +0xA8)
void PerspectiveOf(float vertical, float aspect, std::array<float, 16>& proj, float zn = 0.1f, float zf = 1000.0f);

// One part of a 3D view's wire (the ship and target panels' ViewDrawObject; frame_verb.cpp "the 3D views' wire") from the model
// file its engine instance was made from: the file's VWireData whose first 16 bytes are `header` (wire.txt's `wire=`), its lines
// read as the HUD's own model reader reads them (core\game\meshdata.h ReadWire). `file` DATA-relative or with a ...\data\ path
// before it. False with `why` naming what is missing (the file, the header, two different wires of one header, the VMeshData,
// its vertex format, an index past it).
struct WirePoints
{
    shipshape::WireLines lines; // in the part's frame
    std::string where;          // the file and the VWireData's node
};
bool LoadWirePart(Install& in, const std::string& file, const std::vector<u8>& header, WirePoints& out, std::string& why);

// The install's own render-state defaults the interface pass inherits (docs\game\rendering.md, audit 329_): rp8's
// [RenderPipeline] overrides from EXE\dacom.ini (ALPHATESTENABLE, ALPHAFUNC, ALPHAREF, zfunc) and the stage-0 mip filter
// the exe re-asks every frame (0x424F30 sets TSS(0, MIPFILTER, [0x610860]); the dword read from the install's
// Freelancer.exe file through its section table). False with `how` naming what is missing (fail closed).
bool ReadInstallStates(const std::string& root, InstallStates& out);
// A Freelancer.exe dword by its virtual address, from the install's file (the PE section table maps it). False for an exe
// whose code is SafeDisc-encrypted on disk (the CD's: sections stxt774 / stxt371, docs\MOD_COMPATIBILITY.md "The vanilla
// game's Freelancer.exe") unless a decrypted exe of the same build stands in for its code (SetCodeExe): never ciphertext.
bool ExeDword(const std::string& root, u32 va, u32& value);
// The file the install's code is read from: EXE\Freelancer.exe, or the stand-in SetCodeExe named for this install
std::string ExeFile(const std::string& root);
// An exe whose sections name SafeDisc's (stxt*): its .text / .data are ciphertext on disk. False also when unreadable.
bool ExeEncrypted(const std::string& exePath);
// A decrypted exe of the same build stands in for an install's own encrypted one: the .text, .rdata and .data sections'
// virtual addresses and sizes of the install's exe must equal the stand-in's (checked; false with `why` otherwise)
bool SetCodeExe(const std::string& root, const std::string& exePath, std::string& why);

// The time into a material animation a texture transform shows (the inverse of FillUvMatrix for one-frame animations): what
// a capture's draw tells the clock was. -1 when the transform does not say (no rate on u or v).
float AnimTimeOf(const MatAnim& a, const std::array<float, 16>& tt);
} // namespace classic
