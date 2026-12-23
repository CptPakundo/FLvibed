"""dockcam_sweep.py --instance <n> --bases <bases.tsv> --out <folder> [--world <k>] [--straight] [--rest] <save,...|all>

The dealer camera's sweep of every view change on route 1's world (flbench world; a host already running on <n>, world <k> started):
per save, in its equipment room: every hardpoint in hand (and the whole ship), flown to from the one before (the hand turned in the
first flight), and from each the room's own CHANGE VIEW (the game's move from our pose, then ours back), then the CLOSING (the camera
sent home), then the OPENING (the dealer's hotspot clicked: the game's own move to its desk and back; last, as it opens the page). --rest: also the hand at rest turned to its limits and zoomed at every hardpoint (the clipping sweep of lane dockcam).
--straight: the game's own moves flown on their own straight way (TEST `straight 1`: the old way, judged the same).
Every frame's path row (modules\\hud\\src\\h2_dockcam.cpp `hud2 core cam path`: stage dt eye3 at3 wallcut shipcut wallnear behind
hand3 crossed apart reaches steered flying moved drift). A frame fails by:
  CUT      the near plane's box meets a room triangle or the ship's (wallcut or shipcut > 0): the picture shows an inside
  THROUGH  the eye went through a wall since the frame before (crossed 1)
  STILL    a view change under way (flying 1) whose pose did not move since the frame before (moved 0): a held picture (not where the
           game's own move goes from a pose to that same pose, steered 3: nothing to fly)
  JUMP     the eye leaves the line it came on in one frame (a flip between two eyes, a cut, a stop or start at speed): jumps()
  VEILED   (reported, not a fail) a wall between the eye and the aimed point
  cut1     (reported, not a fail) CUT with ours judged by the box as deep as before 18 Dec 23:00 (our near plane never under 1 m; the
           path's columns 23-24): a change of the measure told apart from the flight's
Fails closed: a segment is JUDGED only with frames, the room's walls read, and (hardpoints) stage 1 why "on it"; the game's moves seen
are counted (a CHANGE VIEW or an opening with no move frame is NOT JUDGED; NO MOVE where nothing flew at all, e.g. br05_02_base's
equipment room, whose CHANGE VIEW moves no camera with ours off either; an opening with no frame where the status's count of the
game's moves is the same before the click and after it).
<bases.tsv>: save, base, ship, scene per line (tab-separated); the saves are the world's (docked in the base, the ship flown).
Writes <out>\\<save>_<segment>.tsv per segment and <out>\\summary_w<k>.tsv (one line per segment). A clip: caption_clip.py."""
import argparse, os, re, shutil, subprocess

ap = argparse.ArgumentParser()
ap.add_argument('--instance', required=True)
ap.add_argument('--bases', required=True)
ap.add_argument('--out', required=True)
ap.add_argument('--world', default='0')
ap.add_argument('--straight', action='store_true')
ap.add_argument('--rest', action='store_true')
ap.add_argument('saves')
a_ = ap.parse_args()
L = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))  # (the tree this tool is in)
FB = os.path.join(L, 'build', 'bench', 'flbench.exe')
OUT = a_.out
os.makedirs(OUT, exist_ok=True)
K = a_.world
rows = [l.split('\t') for l in open(a_.bases).read().splitlines() if l]
want = None if a_.saves == 'all' else a_.saves.split(',')
if want:  # (in the order given)
    rows = sorted((r for r in rows if r[0] in want), key=lambda r: want.index(r[0]))


def w(*lines):
    lines = [re.sub(r'^(\w+) 0\b', r'\g<1> ' + K, x) for x in lines]
    r = subprocess.run([FB, 'world', '--call', '--instance', a_.instance, *lines], capture_output=True, text=True, timeout=1800, cwd=L)
    return r.stdout + r.stderr


def cam(*words):
    return ['read 0 hud2 core cam ' + x for x in words]


AT_REST = [('stick 1 0', 25), ('stick -1 0', 25), ('stick 0 1', 25), ('stick 0 -1', 25), ('stick 1 1', 25), ('stick -1 -1', 25), ('stick 1 -1', 25), ('stick -1 1', 25),
           ('stick 0 0', 20), ('wheel 6', 25), ('stick 1 0', 20), ('stick -1 0', 20), ('stick 0 1', 20), ('stick 0 -1', 20), ('stick 0 0', 15),
           ('wheel -12', 25), ('stick 1 0', 20), ('stick -1 0', 20), ('stick 0 1', 20), ('stick 0 -1', 20), ('stick 0 0', 15), ('wheel 6', 20)]


def item(kind):  # (a vanilla item for an empty hardpoint of that kind: the test word wants one)
    return 'li_turret01_mark01' if 'turret' in kind else 'ge_s_cm_01' if 'cm' in kind else 'mine01_mark01' if 'mine' in kind else 'ge_s_thruster_01' if 'thruster' in kind else 'torpedo01_mark01' if 'torpedo' in kind else 'li_gun01_mark01'


JUMP_LEAST, JUMP_SHARE = 0.25, 0.6  # (metres a frame; the share of the steps either side it is judged against)


def jumps(eyes):
    """the frames whose eye leaves the line it came on: the change of step (p[i+1] - 2 p[i] + p[i-1]) over JUMP_LEAST metres and over
    JUMP_SHARE of the two steps' lengths (a flip between two eyes, a cut, a start or stop at speed in one frame)"""
    out = set()
    for i in range(1, len(eyes) - 1):
        a, b, c = eyes[i - 1], eyes[i], eyes[i + 1]
        if a is None or b is None or c is None:
            continue
        acc = sum((c[k] - 2 * b[k] + a[k]) ** 2 for k in range(3)) ** 0.5
        s = sum((b[k] - a[k]) ** 2 for k in range(3)) ** 0.5 + sum((c[k] - b[k]) ** 2 for k in range(3)) ** 0.5
        if acc > JUMP_LEAST and acc > JUMP_SHARE * s:
            out.add(i)
    return out


def judge(path):
    n = cut = cut1 = through = still = veiled = game = steered = flying = 0
    first, drift = None, 0.0
    lines = open(path).read().splitlines()
    eyes = []
    for l in lines:
        c = l.split('\t')
        eyes.append(tuple(float(x) for x in c[2:5]) if len(c) >= 22 and c[20] != '2' else None)  # (moved 2: the frame before not traced)
    jump = jumps(eyes)
    for i, l in enumerate(lines):
        c = l.split('\t')
        if len(c) < 22:
            continue
        n += 1
        if i in jump and first is None:
            first = i
        game += c[0] == '3'
        steered += c[18] == '2'  # (round the ship: 1 is the move's own straight way, flown by our clock)
        flying += c[19] == '1'
        bad = float(c[8]) > 0 or float(c[9]) > 0
        st = i > 0 and c[19] == '1' and c[20] == '0' and c[18] != '3'  # (3: the game's move from a pose to that pose: nothing to fly)
        cut += bad
        cut1 += len(c) >= 24 and (float(c[22]) > 0 or float(c[23]) > 0)  # (the box as deep as before 18 Dec 23:00: counted, not judged)
        through += c[15] == '1'
        still += st
        veiled += c[11] == '1'
        drift = max(drift, float(c[21]))
        if (bad or c[15] == '1' or st) and first is None:
            first = i
    return dict(frames=n, cut=cut, cut1=cut1, through=through, still=still, jump=len(jump), veiled=veiled, game=game, steered=steered, flying=flying, drift=drift, first=first)


summ = open(os.path.join(OUT, 'summary_w%s.tsv' % K), 'a')


GL = {'n': None, 'tries': []}


def segment(save, base, ship, name, lines, need_game, need_on, quiet_if=None, extra=None):
    a = w(*lines, *cam('status', 'path'))
    m = re.search(r'frames: (\S.*?\.tsv)', a)
    st = re.search(r'stage=(\d) why="([^"]*)"', a)
    walls = re.search(r'walls (\d+) cells', a)
    dst = os.path.join(OUT, '%s_%s.tsv' % (save, name))
    if m:
        shutil.copyfile(m[1], dst)
    j = judge(dst) if m else judge(os.devnull)
    ok = bool(m and walls and int(walls[1]) > 0 and j['frames'] > 0)
    if need_on:
        ok = ok and bool(st and st[1] == '1' and st[2] == 'on it')
    if need_game:
        ok = ok and j['game'] > 0
    res = 'NOT JUDGED' if not ok else 'FAIL' if j['cut'] or j['through'] or j['still'] or j['jump'] else 'pass'
    if need_game and m and walls and int(walls[1]) > 0 and j['frames'] > 0 and j['game'] == 0:
        # (no move of the game's seen: its frames, a flight of ours going on, still judged - a fault FAILS; nothing flew at all: NO MOVE,
        # the room's CHANGE VIEW moving no camera, the game's own way too, br05_02_base's one view; else NOT JUDGED)
        res = 'FAIL' if j['cut'] or j['through'] or j['still'] or j['jump'] else 'NO MOVE' if j['flying'] == 0 else 'NOT JUDGED'
    seen = re.findall(r"the game's moves: (\d+) seen", a)
    if need_game and m and j['frames'] == 0 and len(seen) >= 2 and seen[0] == seen[-1] and 'FAILED' not in a:
        res = 'NO MOVE'  # (the game's moves counted before the click and after it the same: it moved no camera, br05_02_base's dealer)
    # (the glide's catches in this segment: the status's count since the one before - a planner's fault the glide hid stays seen)
    g = re.findall(r'jumps glided (\d+)', a)
    now = int(g[-1]) if g else None
    j['glided'] = (now - GL['n'] if GL['n'] is not None and now >= GL['n'] else now) if now is not None else '?'
    GL['n'] = now
    # (the camera's distance from the room move's goal before the click and after it, and whether a move runs: a click from the goal)
    goals = re.findall(r'running=(\d) goal .*?the camera from its goal (\S+) m', a)
    if need_game and goals:
        j['goal_before'], j['goal_after'], j['ran_after'] = goals[0][1], goals[-1][1], goals[-1][0]
    if quiet_if and res == quiet_if:  # (a try the caller repeats: not written, but kept for the row that is)
        GL['tries'].append('%s/%s' % (j.get('goal_before', '?'), j.get('goal_after', '?')))
        return res
    j.update(extra or {})
    summ.write('%s\t%s\t%s\t%s\t%s\t%s\twhy=%s\twalls=%s\n' % (save, base, ship, name, res, '\t'.join('%s=%s' % kv for kv in j.items()), st[2] if st else '?', walls[1] if walls else '?'))
    summ.flush()
    print(save, ship, name, res, ' '.join('%s=%s' % kv for kv in j.items() if kv[0] in ('frames', 'cut', 'cut1', 'through', 'still', 'jump', 'game', 'steered', 'glided', 'views', 'retries', 'no_move_goal')), flush=True)
    if res == 'NOT JUDGED':  # (why: the first failed line of the call, else its end)
        f = re.search(r'^FAILED .*$', a, re.M)
        print('  not judged:', f[0][:300] if f else re.sub(r'\s+', ' ', a[-300:]), flush=True)
    return res


for save, base, ship, scene in rows:
    t = w('render 0 off', 'park 0 ' + save, 'hold 0', 'step 0 30', 'read 0 goto Equipment', 'step 0 600', *cam('on -', 'off', 'straight %d' % (1 if a_.straight else 0)),
          'step 0 5', *cam('path clear', 'points'), 'read 0 hotspots')
    pts = re.findall(r'cam points\n(.*)', t)
    # the room's own CHANGE VIEW (the game's 2 s move from wherever the camera is) and the dealer's hotspot (behaviour 8)
    view = next(iter(sorted(set(re.findall(r'\b(\w*ROOM_RIGHT\w*)\b', t)), key=len)), None)
    dealer = next(iter(re.findall(r'^(\S+)\s+\S+\s+\S+\s+behaviour=8\b', t, re.M)), None)
    if 'FAILED' in t or not pts or 'none read' in pts[-1]:
        print(save, base, ship, 'NOT REACHED', re.sub(r'\s+', ' ', t[-300:]), flush=True)
        summ.write('%s\t%s\t%s\t-\tNOT REACHED\n' % (save, base, ship)); summ.flush()
        continue
    # (the ship's models read before the first flight is judged: the whole ship taken first)
    pre = w(*cam('on -'), 'until 0 900 why="on.it" read 0 hud2 core cam status', 'step 0 60', *cam('status', 'path clear'))
    g0 = re.findall(r'jumps glided (\d+)', pre)
    GL['n'], GL['tries'], views = (int(g0[-1]) if g0 else None), [], 0
    hps = [p for p in pts[-1].split() if re.match(r'hp(weapon|turret|torpedo|mine|cm|thruster|shield)\d', p.lower())] + ['-']
    for i, p in enumerate(hps):
        name, mounted = p.rstrip('*'), p.endswith('*')
        it = '' if mounted or name == '-' or name.startswith('hpshield') else ' item=' + item(name.lower())
        lines = cam('on ' + name + it) + (cam('stick 1 0') + ['step 0 30'] + cam('stick 0 0') + ['step 0 45'] if i == 0 else ['step 0 75'])
        if a_.rest:
            for h, k in AT_REST:
                lines += cam(h) + ['step 0 %d' % k]
        segment(save, base, ship, name if name != '-' else 'whole', lines, False, True)
        if view:  # the game's own move from our pose, then ours back to the hardpoint
            segment(save, base, ship, (name if name != '-' else 'whole') + '_view', ['read 0 goto ' + view, 'step 0 220'], True, False)
            views += 1
    # the closing: the camera flown home (in the world the pad's B moves no camera: HUD 2's page closed, the room's view stands)
    segment(save, base, ship, 'closing', cam('off') + ['step 0 90', 'press 0 B 2', 'step 0 60'], False, False)
    # the opening last (it opens the dealers' page where the room has one, whose hardpoint then wins over the test word's): the
    # game's own move to the dealer's desk and, the game's window being HUD 2's page, back
    # (the room's views are cycled once per hardpoint: after an odd count the camera stands on the dealer's desk view (0.000 m from the
    # move's goal), and the game skips the leg to the desk - dock_camera 0 the same (probe 19 Dec, ku01_02_base). In a fresh world it
    # still runs the way back (one move seen); in long-run worlds of the six-world sweep of 19 Dec not even that, for 24 of 36 freighter
    # openings: that part not pinned. A click that moved nothing
    # is then not written: the page closed, the room turned on one view, unjudged, and the click tried again, up to three times; a
    # room with one view stays NO MOVE)
    if dealer:
        opening = [*cam('status'), 'until 0 600 ^clicked goto ' + dealer, 'step 0 300']
        # (each row says how many view changes stood before its click, how many clicks moved nothing first, and for those the camera's
        # distance from the room move's goal before / after the click: 0 / 0 is a click from the goal itself)
        for n in range(3):
            last = n == 2 or not view
            extra = dict(views=views, retries=n, no_move_goal=','.join(GL['tries']) or '-')
            if segment(save, base, ship, 'opening', opening, True, False, None if last else 'NO MOVE', extra) != 'NO MOVE' or last:
                break
            w('press 0 B 2', 'step 0 60', 'read 0 goto ' + view, 'step 0 220', *cam('path clear'))
            views += 1
    else:
        summ.write('%s\t%s\t%s\topening\tNOT JUDGED\tno dealer hotspot\n' % (save, base, ship)); summ.flush()
