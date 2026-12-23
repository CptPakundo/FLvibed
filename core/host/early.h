// FLvibed - the early stage: what runs when FLvibed.dll stands FIRST in dacom.ini [Libraries] (docs\design\modules.md "The start").
#pragma once

namespace early
{
// DACOM is loading its list and has not come to RP8.dll: FLvibed's start is not possible yet (it hooks RP8's imports and goes
// over the other plugins' patches). False once a load was given up (below).
bool AtListStart();

// The early stage: the file opens and the list's lines as the choices ask (core\game\choices\view.h; `apply` false: as
// installed), and `start` run once at the list's end, its threads let go when it is over. False: DACOM is not the one known,
// or another mod reads its list; nothing is hooked.
bool Begin(bool apply, void (*start)());

// The list as DACOM was given it: its lines in order, a choice's in the place of the file's, one left out as a comment. Empty: the
// early stage did not run, DACOM reads its file itself.
const std::vector<std::string>& Given();

// After Begin's false. True: let this load go; the line at the list's end loads the library again, and AtListStart is false from
// then on (once a process). False: no other line comes, or it could not be remembered: start now, the old way.
bool GiveUpThisLoad();
bool Refused(); // ... it was

// The whole start is about to run, at either place: the opens of the libraries loaded by then, the other resources.dll, the
// startup movies, the choices that are bytes of a library; what the early stage did goes to the log.
void Opens(bool apply);
void Strings();
void Movies();
void Bytes();
void Report();

void Say(const std::string& line);                             // a line of the log, kept until it is open
bool ReadWhole(const std::string& path, std::string& bytes); // a file as installed, whatever stands in the view
bool RendererFile(const char* name);                           // a settings file the renderer reads as it loads, before the late start

// No library comes or goes while one of these stands (in DllMain the lock is held already): for a short walk over the process's
// modules, with nothing in it that loads a library.
class LoaderLock
{
public:
    LoaderLock();
    ~LoaderLock();
    LoaderLock(const LoaderLock&) = delete;
    LoaderLock& operator=(const LoaderLock&) = delete;

private:
    bool m_held = false;
    ULONG_PTR m_cookie = 0;
};
} // namespace early
