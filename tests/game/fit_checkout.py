r"""A checkout with named hardpoints (core\game\screens\fit_direct.h; docs\game\bases.md), run in a held world: a fighter and a
freighter, each docked at two equipment dealers. Judged by the game's own lists, not by the plan: after every step the server's
list (`equipment`: Server.dll's) and the client's must hold the same items, and both must be what THIS file expects; then the
save the game writes, that save loaded, and the ship in space: each weapon group's guns fire and no other.

  the world's host first (PowerShell, in the background): build\bench\flbench.exe world --host --instance <n>
  <python> -I tests\game\fit_checkout.py --instance <n> --save <save folder of world 0> [--only fighter@Li01_01,...] [--refusals]

The saves it makes there (SaveF1.. and the game's own new ones) are deleted at the end. Exit 0 all as expected, 1 not."""
import argparse, glob, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ap = argparse.ArgumentParser()
ap.add_argument('--instance', required=True)
ap.add_argument('--save', required=True)
ap.add_argument('--only', default='')
ap.add_argument('--refusals', action='store_true', help='the refusals only')
opt = ap.parse_args()
bad = 0

def call(*lines):
    r = subprocess.run([os.path.join(ROOT, 'build', 'bench', 'flbench.exe'), 'world', '--call', '--instance', opt.instance, *lines],
                       capture_output=True, text=True, timeout=600)
    out = re.split(r'(?m)^> .*\n', r.stdout)[1:]
    if len(out) != len(lines):
        sys.exit('the host did not answer every line:\n' + r.stdout[-2000:] + r.stderr[-500:])
    return [re.sub(r'(?m)^(= ok.*|= FAILED.*|host: .*|call: .*|read \d+ .*:)$', '', x).strip() for x in out]
def one(line): return call(line)[0]
def say(ok, what):
    global bad
    print(('ok    ' if ok else 'WRONG ') + what, flush=True)
    bad += not ok
    return ok

# ---- saves
def dec(b):
    if b[:4] != b'FLS1':
        return b.decode('latin-1')
    k = b'Gene'
    return bytes(c ^ (((k[i % 4] + i) & 255) | 128) for i, c in enumerate(b[4:])).decode('latin-1')
def table():
    t = []
    for x in range(256):
        for _ in range(8):
            x = (x >> 1) ^ ((0xA001 << 14) & 0xFFFFFFFF) if x & 1 else x >> 1
        t.append(x)
    return t
T = table()
def arch(nick):
    c = 0
    for b in nick.lower().encode('latin-1'):
        c = (c >> 8) ^ T[(c ^ b) & 0xFF]
    return (int.from_bytes(c.to_bytes(4, 'little'), 'big') >> 2) | 0x80000000
def make_save(name, system, base, ship, rank=10):
    """SaveC701 docked there in that ship; its second gun in the second weapon group"""
    t = dec(open(os.path.join(opt.save, 'SaveC701.fl'), 'rb').read())
    for k, v in (('ship_archetype', arch(ship)), ('system', system), ('base', base), ('rank', rank)):
        t = re.sub(r'(?m)^%s = [^\r\n]+' % k, '%s = %s' % (k, v), t, count=1)
    t = t.replace('wg = 0, HpWeapon02', 'wg = 1, HpWeapon02')
    open(os.path.join(opt.save, name + '.fl'), 'w', encoding='latin-1', newline='').write(t)
def read_save(path):
    t = dec(open(path, 'rb').read())
    items = [(int(a), hp.strip().lower(), 1, 1) for a, hp in re.findall(r'(?m)^equip = (\d+), ([^,\r\n]*),', t)]
    items += [(int(a), '', 0, int(n)) for a, n in re.findall(r'(?m)^cargo = (\d+), (\d+)', t)]
    groups = {}
    for g, hp in re.findall(r'(?m)^wg = (\d+), (\S+)', t):
        groups.setdefault(int(g), set()).add(hp.lower())
    return sorted(items), int(re.search(r'(?m)^money = (\d+)', t)[1]), groups

# ---- the game's lists
class State: pass
def park(save):
    a = one('open 0 ' + save)
    if 'docked, held' not in a:
        sys.exit('the world did not park on %s: %s' % (save, a))
def read():
    c, s = call('read 0 dealprobe state', 'read 0 equipment')
    st = State()
    st.cash = int(re.search(r'cash=(\d+)', c)[1])
    st.hold = float(re.search(r'hold=([\d.]+)/', c)[1])
    st.by_id = {}
    for i, a, n, m, hp in re.findall(r'item id=(\d+) arch=(0x\w+) count=(\d+) health=\S+ mounted=(\d) mission=\d hp=(\S*)', c):
        st.by_id[int(i)] = (int(a, 16), '' if hp == 'BAY' else hp.lower(), int(m), int(n))
    st.server = {int(i): (int(a), '' if hp == 'BAY' else hp.lower(), int(m), int(n))
                 for a, i, n, m, hp in re.findall(r'arch=(\d+) id=(\d+) count=(\d+) mounted=(\d) hp=(\S*)', s)}
    # the asks name hardpoints in any case: every list must hold the ship's own spelling
    names = set(re.findall(r'mounted=1 mission=\d hp=(Hp\S+)', c))
    other = (set(re.findall(r' hp=(hp\S+)', c + s, re.I)) | {h for r in re.findall(r'(?m)^  group \d+:([^\r\n]*)', c) for h in r.split()}) - names
    if other:
        say(False, 'hardpoints in another spelling than the client\'s list: %s' % sorted(other))
    st.groups = {int(g): set(r.lower().split()) for g, r in re.findall(r'(?m)^  group (\d+):([^\r\n]*)', c)}
    return st
def rows(items): return sorted(items.values() if isinstance(items, dict) else items)
def stacked(items):
    """unmounted items of one kind as one (the save writes them as the lists hold them, a stack or not)"""
    d = {}
    for a, hp, m, n in items:
        d[(a, hp, m)] = d.get((a, hp, m), 0) + n
    return sorted(d.items())

class Ship:
    """what this file expects the ship to be, changed by each step in plain words"""
    def __init__(s, st):
        s.items, s.cash, s.groups = dict(st.by_id), st.cash, {g: set(v) for g, v in st.groups.items()}
        s.new = []
    def off(s, i):
        a, hp, m, n = s.items[i]
        s.items[i] = (a, '', 0, n)
        for g in s.groups.values(): g.discard(hp)
        return hp
    def on(s, i, hp, groups):
        a, _, _, n = s.items[i]
        s.items[i] = (a, hp, 1, n)
        for g in groups: s.groups.setdefault(g, set()).add(hp)
    def at(s, hp): return next(i for i, v in s.items.items() if v[1] == hp)
    def of(s, hp): return [g for g, v in s.groups.items() if hp in v]

def go(ship, what, asks, buys, rounds=0):
    """one checkout; buys: [(arch, hardpoint or '', price)]. -> the ids of what was bought, in order"""
    before = set(ship.items)
    r = one('read 0 dealprobe fit ' + asks)
    if not r.startswith('fit sent'):
        return say(False, '%s: %s' % (what, r)) or []
    print('      %s: %s' % (what, re.sub(r'\s*\n\s*', ' | ', r)))
    call('step 0 20')
    st = read()
    ids = sorted(i for i in st.by_id if i not in before)
    for a, hp, price in buys:
        i = next((i for i in ids if i not in ship.items and st.by_id[i][:2] == (a, hp)), None)
        if i is None:
            say(False, '%s: 0x%08X did not come to %s' % (what, a, hp or 'the hold'))
            continue
        ship.items[i] = (a, hp, 1 if hp else 0, 1)
        ship.cash -= price
    if rounds: # (the one new stack)
        i = [i for i in ids if i not in ship.items]
        if say(len(i) == 1 and st.by_id[i[0]][1:] == ('', 0, rounds), '%s: %d rounds in the hold' % (what, rounds)):
            ship.items[i[0]] = st.by_id[i[0]]
    say(rows(ship.items) == rows(st.by_id), what + ': the client\'s list is the one expected' + diff(ship.items, st.by_id))
    say(st.by_id == st.server, what + ': the server\'s list is the client\'s, ids too' + diff(st.by_id, st.server))
    say(st.cash == ship.cash, '%s: credits %d, expected %d' % (what, st.cash, ship.cash))
    say({g: v for g, v in st.groups.items() if v} == {g: v for g, v in ship.groups.items() if v}, '%s: weapon groups %s, expected %s' % (what, st.groups, ship.groups))
    settled = one('read 0 dealprobe settled')
    say(settled.startswith('settled EQUAL'), what + ': ' + settled.split('\n')[0])
    models = dict(re.findall(r' (\w+)=(0x\w+)', settled.split('models:')[1]))
    want = {v[1]: v[0] for v in ship.items.values() if re.match(r'hp(weapon|turret|shield)', v[1])}
    got = {h.lower(): int(a, 16) for h, a in models.items() if re.match(r'(?i)hp(weapon|turret|shield)', h)}
    say(got == want, what + ': the ship in the room shows them' + ('' if got == want else ': shows %s, has %s' % (got, want)))
    return ids
def diff(a, b): return '' if rows(a) == rows(b) else '\n      only left: %s\n      only right: %s' % ([x for x in rows(a) if x not in rows(b)], [x for x in rows(b) if x not in rows(a)])
def prices():
    return {n: (int(g, 16), int(p)) for l in call('read 0 dealprobe list equip 0', 'read 0 dealprobe list equip 2')
            for g, p, n in re.findall(r'row \d+ good=(0x\w+) stock=\d+ price=(\d+) .*?"([^"]+)"', l)}

# ---- the six cases, then one list of many, the save, the load and space
def six(name, save, weapon_a, weapon_b, turret, free):
    print('\n== ' + name)
    park(save)
    p = prices()
    if weapon_a not in p or weapon_b not in p:
        return say(False, '%s: the dealer sells neither: %s' % (name, sorted(p)))
    (a, pa), (b, pb) = p[weapon_a], p[weapon_b]
    ship = Ship(read())
    say(ship.of('hpweapon02') == [1], name + ': the second gun starts in the second weapon group: %s' % ship.groups)
    # (3) into the hold, a hardpoint that takes it free
    held = go(ship, name + ' (3) buy into the hold', 'buy:0x%X' % a, [(a, '', pa)])[0]
    # (1) onto a named free one (not the one the game would pick where there is a choice)
    ship.groups[0].add(free)
    go(ship, name + ' (1) buy onto ' + free, 'buy:0x%X@%s' % (a, free), [(a, free, pa)])
    # (2) onto a taken one: its gun to the hold, the new one in its groups
    old, g = ship.at('hpweapon02'), ship.of('hpweapon02')
    ship.off(old)
    for x in g: ship.groups[x].add('hpweapon02')
    go(ship, name + ' (2) buy onto the taken hpweapon02', 'buy:0x%X@HpWeapon02' % b, [(b, 'hpweapon02', pb)])
    # (6) a mounted one into the hold
    first = ship.at('hpweapon01')
    ship.off(first)
    go(ship, name + ' (6) unmount hpweapon01', 'put:%d' % first, [])
    # (5) a mounted one to another hardpoint, its group with it
    mover = ship.at('hpweapon02')
    g = ship.of('hpweapon02')
    ship.off(mover); ship.on(mover, 'hpweapon01', g)
    go(ship, name + ' (5) move hpweapon02 to hpweapon01', 'put:%d@hpweapon01' % mover, [])
    # (4) from the hold onto a named one
    ship.on(held, 'hpweapon02', [0])
    go(ship, name + ' (4) mount from the hold on hpweapon02', 'put:%d@hpweapon02' % held, [])
    # one list: two change places, one is bought onto a taken hardpoint, one into the hold, one is sold
    i1, i2 = ship.at('hpweapon01'), ship.at('hpweapon02')
    g1, g2 = ship.of('hpweapon01'), ship.of('hpweapon02')
    ship.off(i1); ship.off(i2)
    ship.on(i1, 'hpweapon02', g1); ship.on(i2, 'hpweapon01', g2)
    out = ship.at(free); gf = ship.of(free)
    ship.off(out)
    for x in gf: ship.groups[x].add(free)
    credit = int(re.search(r'id=%d arch=\S+ class=\d+ count=1 health=\S+ old=\d credit1=(\d+)' % old, one('read 0 dealprobe list equip 0'))[1])
    del ship.items[old]
    ship.cash += credit
    go(ship, name + ' one list of five', 'put:%d@hpweapon02 put:%d@hpweapon01 buy:0x%X@%s buy:0x%X sell:%d' % (i1, i2, a, free, b, old),
       [(a, free, pa), (b, '', pb)])
    more(name, ship, p, free, turret)
    # the save the game writes
    had = set(glob.glob(os.path.join(opt.save, '*.fl')))
    r = one('read 0 menuprobe save fit checkout')
    call('step 0 30')
    made = [f for f in glob.glob(os.path.join(opt.save, '*.fl')) if f not in had]
    if not say(len(made) == 1, name + ': the game saved: ' + r.split('\n')[0]):
        return
    items, money, groups = read_save(made[0])
    want = {g: v for g, v in ship.groups.items() if v}
    say(stacked(items) == stacked(rows(ship.items)), name + ': the save\'s list' + diff(rows(items), rows(ship.items)) * (stacked(items) != stacked(rows(ship.items))))
    say(money == ship.cash and groups == want, '%s: the save\'s credits %d (%d) and groups %s (%s)' % (name, money, ship.cash, groups, want))
    file = os.path.basename(made[0])[:-3]
    print('      straight into space')
    space(name, read())
    print('      the save loaded')
    park(file)
    st = read()
    say(stacked(rows(st.by_id)) == stacked(rows(ship.items)) and rows(st.by_id) == rows(st.server) and st.cash == ship.cash,
        name + ': loaded again, client and server' + (diff(ship.items, st.by_id) if stacked(rows(st.by_id)) != stacked(rows(ship.items)) else ''))
    say({g: v for g, v in st.groups.items() if v} == want, '%s: loaded again, groups %s' % (name, st.groups))
    space(name, st)
    os.remove(made[0])

def more(name, ship, p, free, turret):
    if 'freighter' in name:
        # a turret onto one of five free hardpoints that all take it, and a shield over the one that stands
        t, pt = p[turret]
        ship.groups[0].add('hpturret03')
        go(ship, name + ' a turret onto hpturret03', 'buy:0x%X@HpTurret03' % t, [(t, 'hpturret03', pt)])
        f, pf = p['Sentry Fr. Shield']
        old = ship.at('hpshield01')
        ship.off(old)
        go(ship, name + ' a shield over the mounted one', 'buy:0x%X@hpshield01' % f, [(f, 'hpshield01', pf)])
        return
    # a launcher over a gun: its free rounds come with it (in its price), and it joins no group by itself (the game's rule)
    m, pm = p['Javelin Missile']
    ship.off(ship.at(free))
    go(ship, name + ' a launcher with its rounds', 'buy:0x%X@%s' % (m, free), [(m, free, pm)], rounds=10)

def launch():
    for _ in range(12):
        h, m = call('read 0 hotspots', 'get 0 mode')
        if 'mode = space' in m:
            call('step 0 120')
            return True
        if 'busy' in h.split('\n')[-1]:
            call('read 0 tap USER_CANCEL', 'step 0 120')
        elif 'IDS_HOTSPOT_LAUNCH' in h:
            call('read 0 goto launch', 'step 0 30')
        else:
            area = next((a for a in ('Cityscape', 'Planetscape', 'Deck') if re.search(r'(?m)^%s\s' % a, h)), 'Cityscape')
            call('read 0 goto ' + area, 'step 0 120')
    return False
def guns():
    return {hp.lower(): (int(i), act == '1', float(e)) for i, act, e, hp in re.findall(r'subobj=(\d+) active=(\d) refire=\S+ elapsed=(\S+) .*? hp=(\S+)', one('read 0 weapons'))}
def space(name, docked):
    if not say(launch(), name + ': in space'):
        return
    st = read_space()
    say(rows(st) == rows(docked.by_id), name + ': the same list in space' + diff(st, docked.by_id))
    on = {v[1] for v in docked.by_id.values() if re.match('hp(weapon|turret)', v[1])}
    for g in (1, 2):
        call('read 0 tap USER_WEAPON_GROUP%d' % g, 'step 0 60', 'pad 0 RT', 'step 0 20')
        w = guns()
        fired = {hp for hp, v in w.items() if v[2] < 0.35}
        call('pad 0 none', 'step 0 60')
        say(set(w) == on, '%s: every gun stands in space: %s' % (name, sorted(w)))
        say(fired == docked.groups.get(g - 1, set()) and fired, '%s: group %d fires %s, stored %s' % (name, g, sorted(fired), sorted(docked.groups.get(g - 1, set()))))
def read_space():
    c = one('read 0 dealprobe items')
    return {int(i): (int(a, 16), '' if hp == 'BAY' else hp.lower(), int(m), int(n))
            for i, a, n, m, hp in re.findall(r'item id=(\d+) arch=(0x\w+) count=(\d+) health=\S+ mounted=(\d) mission=\d hp=(\S*)', c)}

# ---- the refusals: each says why and nothing moved, on the client or the server
def refused(what, asks, word):
    a = read()
    r = one('read 0 dealprobe fit ' + asks)
    call('step 0 20')
    b = read()
    say(r.startswith('fit REFUSED') and word in r and (a.by_id, a.server, a.cash, a.groups) == (b.by_id, b.server, b.cash, b.groups), '%s: %s; nothing moved' % (what, r))
def refusals(save):
    print('\n== the refusals')
    park(save)
    p = prices()
    a, pa = p['Lavablade Mk I']
    b = p['Justice Mk II'][0]
    turret = p['Justice Turret Mk I'][0]
    st = read()
    one_, two = (next(i for i, v in st.by_id.items() if v[1] == h) for h in ('hpweapon01', 'hpweapon02'))
    gun = st.by_id[one_][0]
    refused('the wrong type (a turret on a gun\'s hardpoint)', 'buy:0x%X@hpweapon03' % turret, 'refused by the game (ask 0, need 7,')
    refused('the wrong type (a gun on the thruster\'s hardpoint)', 'buy:0x%X@hpthruster01' % a, 'wrong type')
    refused('the wrong type (a mounted gun on the shield\'s)', 'put:%d@hpshield01' % one_, 'wrong type')
    refused('no such hardpoint', 'buy:0x%X@hpweapon09' % a, 'no such hardpoint')
    refused('a place taken by a gun in the cart', 'buy:0x%X@hpweapon03 buy:0x%X@HpWeapon03' % (a, b), 'place taken in the cart')
    refused('a place taken by a gun in the cart (a move, then a purchase)', 'put:%d@hpweapon03 buy:0x%X@hpweapon03' % (one_, a), 'place taken in the cart')
    refused('one thing asked twice', 'put:%d sell:%d' % (one_, one_), 'asked twice')
    refused('too high a level (the ship takes the class: the game\'s 5)', 'buy:0x%X@hpweapon03' % p['Justice Mk III'][0], 'refused by the game (ask 0, need 5,')
    refused('a class the ship does not take (the game\'s 7)', 'buy:0x%X' % p['Vengeance Mk II'][0], 'refused by the game (ask 0, need 7,')
    # the hold: the mounted gun made to take 15 of the 20 the fighter holds, the bought one 10
    print(one('read 0 dealprobe volume 0x%X 15' % gun), '|', one('read 0 dealprobe volume 0x%X 10' % a))
    refused('a swap of both guns: the second has no room in the hold', 'buy:0x%X@hpweapon01 buy:0x%X@hpweapon02' % (b, b), 'no room')
    refused('into the hold beside a gun that comes off', 'buy:0x%X@hpweapon01 buy:0x%X' % (b, a), 'no room')
    refused('three into the hold', 'buy:0x%X*3' % a, 'no room')
    ship = Ship(st)
    old = ship.at('hpweapon01'); g = ship.of('hpweapon01')
    ship.off(old)
    for x in g: ship.groups[x].add('hpweapon01')
    go(ship, 'one of them has room', 'buy:0x%X@hpweapon01' % b, [(b, 'hpweapon01', p['Justice Mk II'][1])])
    say(read().hold == 15, 'the hold is 15 of 20')
    refused('the next one has none: the hold is full', 'put:%d' % two, 'no room')
    refused('a purchase into the full hold', 'buy:0x%X' % a, 'no room')
    ship.off(two); ship.on(old, 'hpweapon02', [0])
    go(ship, 'a full hold: a gun in it changes with a mounted one', 'put:%d@hpweapon02' % old, [])
    call('read 0 dealprobe volume 0x%X 0' % gun, 'read 0 dealprobe volume 0x%X 0' % a)
    # the money: 100 short of two, enough for one
    cash = read().cash
    one('read 0 cash %d' % (2 * pa - 100 - cash)); call('step 0 20')
    refused('no money for two', 'buy:0x%X buy:0x%X@hpweapon03' % (a, a), 'no money')
    st = read(); ship.cash = st.cash
    ship.groups[0].add('hpweapon03')
    go(ship, 'money for one', 'buy:0x%X@hpweapon03' % a, [(a, 'hpweapon03', pa)])
    credit = int(re.search(r'id=%d arch=\S+ class=\d+ count=1 health=\S+ old=\d credit1=(\d+)' % old, one('read 0 dealprobe list equip 0'))[1])
    spot = ship.at('hpweapon02')
    ship.off(spot); del ship.items[spot]
    ship.groups[0].add('hpweapon02')
    ship.cash += credit
    go(ship, 'a sale pays for the next', 'buy:0x%X@hpweapon02 sell:%d' % (a, spot), [(a, 'hpweapon02', pa)])

def main():
    saves = {'SaveF1': ('Li01', 'Li01_01_Base', 'ge_fighter'), 'SaveF2': ('Li01', SECOND, 'ge_fighter'),
             'SaveF3': ('Li01', 'Li01_01_Base', 'li_freighter'), 'SaveF4': ('Li01', SECOND, 'li_freighter')}
    try:
        for n, v in saves.items():
            make_save(n, *v)
        make_save('SaveF5', 'Li01', 'Li01_01_Base', 'ge_fighter', 0)
        call('stop 0') # (the game lists the saves that stand when it starts)
        if not opt.refusals:
            for n, (_, base, ship) in saves.items():
                name = '%s@%s' % (ship, base)
                if not opt.only or any(o in name for o in opt.only.split(',')):
                    six(name, n, *GUNS[(base, ship)])
        if opt.refusals or not opt.only:
            refusals('SaveF5')
    finally:
        for n in list(saves) + ['SaveF5']:
            p = os.path.join(opt.save, n + '.fl')
            if os.path.exists(p):
                os.remove(p)
    print('\nfit_checkout: ' + ('%d WRONG' % bad if bad else 'all as expected'))
    return 1 if bad else 0

SECOND = 'Li01_02_Base'
# the gun bought onto a free hardpoint and into the hold, the one bought onto a taken one, a turret, the free hardpoint
GUNS = {('Li01_01_Base', 'ge_fighter'): ('Lavablade Mk I', 'Justice Mk II', 'Justice Turret Mk I', 'hpweapon03'),
        ('Li01_01_Base', 'li_freighter'): ('Lavablade Mk I', 'Justice Mk II', 'Justice Turret Mk I', 'hpweapon03'),
        (SECOND, 'ge_fighter'): ('Starbeam', 'Adv. Starbeam', 'Starbeam Turret', 'hpweapon03'),
        (SECOND, 'li_freighter'): ('Starbeam', 'Adv. Starbeam', 'Starbeam Turret', 'hpweapon03')}
if __name__ == '__main__':
    sys.exit(main())
