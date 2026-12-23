// WHAT OTHERS WRITE, INTO THE SIDE CHAT (the maintainer: "not lose functionality present in the original game", "don't disable functionality for
// multiplayer"): every line that enters the game's chat log - a player's or the server's, on whatever channel, a player come or gone, a
// group's or a trade's word, the console's answer - as the game's own chat window shows it, which HUD 2 hides in flight. The log is the one
// source (core\game\screens\mpchat_screen.h News): the player's own line comes back in it once, and the spoken lines FLvibed writes there
// itself are left out, since the side chat has them from the subtitles. Game thread only.
#pragma once
namespace h2chatfeed
{
// once a frame, in every state. `shows`: HUD 2 draws who is talking this frame (core\ui\talk.h Box::core); until then what comes waits, and
// what waited longer than the game's window shows a line goes into the chat's history alone - by the game's own stamp on it, so what came
// while no one asked (HUD 2 off, the mod loaded anew) is as old as it is. A server joined or left: the box starts empty, no line of one
// session in the next
void Step(bool shows);
} // namespace h2chatfeed
