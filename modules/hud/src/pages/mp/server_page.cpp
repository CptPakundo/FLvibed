// FLvibed - the multiplayer front end's windows' descriptions: server_page.h. Each claimed by its class while HUD 2 draws it, the window alive
// and out of sight (Park::Sight), its actions its own controls' (core\game\screens\mpsession_screen.cpp, borrowed; the front end runs outside a game).
#include "server_page.h"

#include "../../h2_menus.h"
#include "../pagelist.h"
#include "game/screens/mpsession_screen.h"

#include <cstdio>
#include <new>

namespace serverpage
{
using mpsession::AccountModel;
using mpsession::CharModel;
using mpsession::CreateModel;
using mpsession::ServerModel;

template <class M> static void Init(void* m) { new (m) M(); }
template <class M> static void Done(void* m) { static_cast<M*>(m)->~M(); }
template <class M, bool (*kRead)(M&, u32)> static bool Read(void* model, u32 root) { return kRead(*static_cast<M*>(model), root); }

// Every field Visit names is read from the window itself: the models hold nothing of their own.
template <class S, int kButtons> static void Buttons(const S& s, const bool (&shown)[kButtons], const bool (&enabled)[kButtons], page::FieldVisitor& v)
{
    v.Field("leaving", s.leaving);
    for (int i = 0; i < kButtons; ++i)
    {
        char name[16];
        snprintf(name, sizeof(name), "shown%d", i);
        v.Field(name, shown[i]);
        snprintf(name, sizeof(name), "enabled%d", i);
        v.Field(name, enabled[i]);
    }
}
template <class S> static void Table(const S& s, page::FieldVisitor& v)
{
    v.Field("rows", s.rows);
    v.Field("selected", s.selected);
    v.Field("selectable", static_cast<int>(s.selectable & 0x7FFFFFFF));
}
static void VisitServer(const void* m, page::FieldVisitor& v)
{
    const ServerModel& o = *static_cast<const ServerModel*>(m);
    Table(o.state, v), Buttons(o.state, o.state.shown, o.state.enabled, v);
}
static void VisitAccount(const void* m, page::FieldVisitor& v)
{
    const AccountModel& o = *static_cast<const AccountModel*>(m);
    Buttons(o.state, o.state.shown, o.state.enabled, v);
}
static void VisitChar(const void* m, page::FieldVisitor& v)
{
    const CharModel& o = *static_cast<const CharModel*>(m);
    Table(o.state, v), Buttons(o.state, o.state.shown, o.state.enabled, v);
    v.Field("result", o.result);
    v.Field("motd", o.motdShown);
    v.Field("details", o.detailsShown);
}
static void VisitCreate(const void* m, page::FieldVisitor& v)
{
    const CreateModel& o = *static_cast<const CreateModel*>(m);
    Buttons(o.state, o.state.shown, o.state.enabled, v);
    v.Field("chars", o.state.chars);
    v.Field("max", o.state.maxChars);
    v.Field("result", o.result);
    v.Field("modal", o.state.modal);
}
constexpr uint32_t Fields(int own, int buttons) { return static_cast<uint32_t>(1 + own + 2 * buttons); }

void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }

#define MP_WINDOW(id, name, M, kClass, read, visit, fields, actions)                                                                              \
    {                                                                                                                                            \
        {id, "multiplayer", page::Kind::Dialog, {mpsession::kClass, name, h2menus::Takes, nullptr}, page::Park::Sight, page::Pause::None, nullptr, \
         0, nullptr, 0, mpsession::actions##Actions, mpsession::actions##ActionCount, nullptr, nullptr, 0, nullptr},                              \
            {sizeof(M), Init<M>, Read<M, mpsession::read>, nullptr, visit, nullptr, fields, Done<M>}, View, page::Opener::Callback, false,         \
    }
const page::DialogDesc kServerList =
    MP_WINDOW("mpservers", "ServerList", ServerModel, kServerClass, ReadServer, VisitServer, Fields(3, mpsessionrules::kServerButtons), kServer);
const page::DialogDesc kAccount =
    MP_WINDOW("mpaccount", "Account", AccountModel, kAccountClass, ReadAccount, VisitAccount, Fields(0, mpsessionrules::kAccountButtons), kAccount);
const page::DialogDesc kCharSelect =
    MP_WINDOW("mpcharsel", "CharSelect", CharModel, kCharClass, ReadChar, VisitChar, Fields(6, mpsessionrules::kCharButtons), kChar);
const page::DialogDesc kCharCreate =
    MP_WINDOW("mpcharcreate", "CharCreate", CreateModel, kCreateClass, ReadCreate, VisitCreate, Fields(4, mpsessionrules::kCreateButtons), kCreate);
#undef MP_WINDOW
PAGE_REGISTER(kServerList);
PAGE_REGISTER(kAccount);
PAGE_REGISTER(kCharSelect);
PAGE_REGISTER(kCharCreate);
} // namespace serverpage
