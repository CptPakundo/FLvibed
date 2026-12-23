"""The threat sphere's ship saves (audit 269_, test only; from lane holoprox's scratch, 284_ S0): copies of one
free-roam save with another ship.
usage: research\tools\ocr\.venv\Scripts\python.exe -I tools\test\harness\mkships.py <DATA dir> <save dir> <base save> <ship nickname>...
Each copy TsShip_<nickname>.fl: ship_archetype = the nickname, the equip lines = the ship's own package (goods.ini
[Good] category = ship: its engine, power plant, scanner, tractor, shield, lights), no weapons. The copies live in the
instance's save folder and go with the restore (they are not in its manifest)."""
import os
import sys

data, saves, base = sys.argv[1], sys.argv[2], sys.argv[3]


def sections(path):
    out, cur = [], None
    for line in open(path, encoding='latin-1'):
        line = line.split(';')[0].strip()
        if not line:
            continue
        if line.startswith('['):
            cur = (line.strip('[]').lower(), [])
            out.append(cur)
        elif cur and '=' in line:
            k, v = line.split('=', 1)
            cur[1].append((k.strip().lower(), v.strip()))
    return out


hull_of, pack = {}, {}
for t, kv in sections(os.path.join(data, 'EQUIPMENT', 'goods.ini')):
    if t != 'good':
        continue
    d = dict(kv)
    if d.get('category') == 'shiphull':
        hull_of[d.get('ship', '').lower()] = d['nickname'].lower()
    elif d.get('category') == 'ship':
        pack[d.get('hull', '').lower()] = [v for k, v in kv if k == 'addon']
text = open(os.path.join(saves, base), encoding='latin-1', newline='').read()
lines = text.split('\r\n')
for ship in sys.argv[4:]:
    # (a ship no dealer sells - a gunboat, a transport - has no package: it keeps the base save's internal equipment)
    addons = pack.get(hull_of.get(ship.lower(), ''))
    out, done = [], False
    for l in lines:
        if l.startswith('ship_archetype'):
            out.append('ship_archetype = ' + ship)
        elif l.startswith('equip =') and addons is None:
            # (round 2b: the base save's shield is kept too - it mounts only where the ship has that hardpoint)
            if l.split(',')[1].strip() == '' or 'HpShield' in l:
                out.append(l)
        elif l.startswith('equip ='):
            if not done:
                for a in addons:
                    nick, hp, n = [x.strip() for x in a.split(',')]
                    out.append('equip = %s, %s, 1' % (nick, '' if hp.lower() == 'internal' else hp))
                done = True
        elif l.startswith('description ='):
            name = 'TS ' + ship
            out.append('description = ' + ''.join('%04x' % ord(c) for c in name))
        else:
            out.append(l)
    path = os.path.join(saves, 'TsShip_%s.fl' % ship)
    open(path, 'w', encoding='latin-1', newline='').write('\r\n'.join(out))
    print(path, len(addons) if addons is not None else 'no package:', 'addons')
