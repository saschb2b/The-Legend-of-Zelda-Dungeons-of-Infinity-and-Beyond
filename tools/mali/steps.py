"""What the pictures that draws.py has counted take on a Mali-G31, in steps, as Mesa's compiler for this chip counts them (its `tuples`: a multiplication and
an addition at once). A comparison of a uniform with a number is settled by the value it had in that draw, and loops over lamps, windows and lights only go
as far as there are any. What the corners and pixels of floors, walls and scenery are like is known in shares, everything else that depends on a corner or
a pixel is counted with both ways."""
import collections, hashlib, json, os, re, subprocess, sys
from shared import BUILD
HERE = str(BUILD / 'mali')
KEPT = os.path.join(HERE, 'known.json')  # shaders that somebody has asked for before
LINE = re.compile(r'SHADER-DB: MESA_SHADER_(\w+) shader: (\d+) inst, (\d+) tuples')
changed = set()  # shaders that this file does not know well enough any more

class Changed(Exception): pass
CARD = '''    if (in_TextureCoord.y < 0.0) {
        show_card();
        return;
    }
'''

def translate(pairs, chip='7093'):
    """(vertex, fragment) files → for each a dictionary POSITION, VARYING, FRAGMENT → steps. The real driver on a chip that is not there."""
    lib = os.path.join(HERE, 'lib')
    env = dict(os.environ, LD_LIBRARY_PATH=lib, LIBGL_DRIVERS_PATH=lib, PAN_GPU_ID=chip, MESA_SHADER_CACHE_DISABLE='true', BIFROST_MESA_DEBUG='shaderdb', LD_PRELOAD=lib + '/libpanfrost_noop_drm_shim.so')
    done = subprocess.run([lib + '/ask', *(path for pair in pairs for path in pair)], capture_output=True, text=True, env=env, timeout=600)
    result = []
    for line in (done.stdout + done.stderr).split('\n'):
        if line.startswith('PAIR '): result.append({})
        elif line.startswith('BAD '): print(line[:300])
        elif (n := LINE.search(line)) and result: result[-1][n[1]] = int(n[3])
    if len(result) != len(pairs): sys.exit(f'mali: the compiler has ended early: {(done.stdout + done.stderr)[-500:]}')
    return result

EMPTY = 4  # steps of a pixel that the game's shader leaves at once
PART = {'x': 0, 'y': 1, 'z': 2, 'w': 3, 'r': 0, 'g': 1, 'b': 2, 'a': 3}

def settled(text, uniforms):
    def value(name, part, index=0):
        return uniforms[name][index][PART[part[1]] if part else 0]
    lit = value('Strength', '.z') if 'Strength' in uniforms and len(uniforms['Strength'][0]) > 2 else 0
    if (lit - 0.08) / 0.92 > 0.99: text = re.sub(r'float room_is_lit\(\) \{.*?\}', 'float room_is_lit() { return 1.0; }', text)
    # loops that end at the first one that is not there
    def count(name, part): return next((i for i, one in enumerate(uniforms.get(name, [])) if one[PART[part]] <= 0), len(uniforms.get(name, [])))
    def bound(match):
        most, body = int(match[2]), match[0]
        for name, part in re.findall(r'if \((\w+)\[i\]\.(\w) <= 0\.0\) break;', match[3]):
            if name in uniforms: most = min(most, count(name, part))
        for name, part in re.findall(r'if \(float\(i\) >= (\w+)\.(\w)\) break;', match[3]):
            if name in uniforms: most = min(most, int(uniforms[name][0][PART[part]] + 0.5))
        return f'for (int i = {match[1]}; i < {most}; i++) {match[3]}'
    text = re.sub(r'for \(int i = (\d+); i < (\d+); i\+\+\) (\{\n[^\n]*break;)', bound, text)
    if (lit - 0.08) / 0.92 <= 0.0: text = text.replace('room_is_lit() > 0.0', 'false')
    for name in 'ScreenHue', 'Stands':
        if name in uniforms: text = text.replace(f'{name} == vec3(0.0)', 'true' if not any(uniforms[name][0]) else 'false')
    # lamps: four and four, each only if it is lit
    if 'LampColour' in uniforms:
        lamps = [one[3] > 0 for one in uniforms['LampColour']] + [False] * 8
        first, second = sum(lamps[:4]), sum(lamps[4:8])
        text = re.sub(r'for \(int i = 0; i < 4; i\+\+\) (\w+\(LampAt\[i\])', rf'for (int i = 0; i < {first}; i++) \1', text)
        text = re.sub(r'for \(int i = 0; i < 4; i\+\+\) (\w+\(LampAt\[i \+ 4\])', rf'for (int i = 0; i < {second}; i++) \1', text)
        text = re.sub(r'if \(colour\.a <= 0\.0\) return;', '', text)
    def constant(match):
        kind, name = match[1], match[2]
        if name not in uniforms: return match[0]
        both = ['true' if one > 0.5 else 'false' for one in uniforms[name][0]]
        return f'const {kind} {name} = {both[0] if kind == "bool" else kind + "(" + ", ".join(both) + ")"};'
    text = re.sub(r'uniform (bool|bvec2) (\w+);', constant, text)
    for one in 'Lighting_RoomRGB0', 'Lighting_RoomRGB1':
        if one in uniforms: text = re.sub(r'i < MaxLights; i\+\+\) ?\{(\s*)if \(float\(i\) >= ' + one + r'\.w\) break;', f'i < {int(uniforms[one][0][3] + 0.5)}; i++){{', text)
    def compared(match):
        name, part, sign, number = match[1], match[2], match[3], float(match[4])
        if name not in uniforms or len(uniforms[name]) != 1 or (not part and len(uniforms[name][0]) != 1): return match[0]
        own = value(name, part)
        return 'true' if {'<': own < number, '>': own > number, '<=': own <= number, '>=': own >= number}[sign] else 'false'
    text = re.sub(r'(?<![\w.\]])(?<![*/+-] )([A-Z]\w*)(\.[xyzwrgba])?(?![\w.\[]) (<=|>=|<|>) (-?\d+\.\d+)(?! *[*/+-])', compared, text)
    # Nearly nothing is of steel. What is level ends early then, so its corners take none of the light that only others need.
    return text.replace('if (is_steel(family)) {', 'if (false) {').replace('if (true && family.x >= 0.0) return;', 'if (true) return;')

def replaced(text, pattern, new, must=True):
    text, n = re.subn(pattern, new, text, flags=re.S)
    if must and not n: raise Changed(pattern)
    return text

def lamps(text, n):
    """the same with only n lamps, all of them close by"""
    first, second = min(n, 4), max(n - 4, 0)
    text = re.sub(r'for \(int i = 0; i < \d+; i\+\+\) (\w+\(LampAt\[i\])', rf'for (int i = 0; i < {first}; i++) \1', text)
    return re.sub(r'for \(int i = 0; i < \d+; i\+\+\) (\w+\(LampAt\[i \+ 4\])', rf'for (int i = 0; i < {second}; i++) \1', text)

ASKS = r'vec3 (shown_there|shown_further)\(([^)]*)\) '  # what asks for the game's light, in the older and the newer way

def patches(text, n):
    """with only n patches of the game's light. -1: nobody asks for them"""
    if n < 0:
        text = re.sub(r'vec3 shown_from\(([^)]*)\) \{\n.*?\n\}', r'vec3 shown_from(\1) { return vec3(place.x + further, normal.x + high, normal.y); }', text, flags=re.S)
        return re.sub(ASKS + r'\{\n.*?\n\}', r'vec3 \1(\2) { return vec3(place.x, normal.x, normal.y); }', text, flags=re.S)
    return re.sub(r'for \(int i = 0; i < \d+; i\+\+\) (\{\n\s+if \(Patches)', rf'for (int i = 0; i < {n}; i++) \1', text)

# What the shares of corners and pixels are of. Each gives the texts to ask for, and what their steps are together. Up to 27 December a corner of a storey is one of a body. Since then it has a
# shader of its own, which has no wind and asks for the game's light once.
def corner_texts(name, text, uniforms):
    if name == 'storey' and 'lies * card' in text: name = 'body'
    lit = sum(one[3] > 0 for one in uniforms.get('LampColour', []))
    many = next((i for i, one in enumerate(uniforms.get('Patches', [])) if one[3] <= 0), 12)
    still = replaced(text, r'if \([^\n]*lies \* card > 0\.5\) \{', 'if (false) {', name == 'body')
    asks = re.search(r'shown_(there|further)\(', re.sub(ASKS, '', text)) and 'room_is_lit() { return 1.0' not in text
    texts = {'none': patches(lamps(still, 0), -1), 'lamps': patches(lamps(still, max(lit, 1)), -1)}
    if name == 'body': texts['wind'] = patches(lamps(text, 0), -1)
    if asks and many: texts['one'] = patches(lamps(still, 0), 1); texts['three'] = patches(lamps(still, 0), 3)
    return texts, max(lit, 1)

def corner_steps(name, shares, of, lit):
    if name == 'storey' and 'wind' in of: name = 'body'
    none = of['none']
    sums = none + max(of['lamps'] - none, 0) / lit * shares.get('lamps', 0)
    if 'wind' in of: sums += max(of['wind'] - none, 0) * shares.get('windy', 0)
    if 'one' in of:
        # Every copy of the question is in there: how often it stands in the text, but a corner only asks as often as it has to.
        copies = 4 if name == 'body' else 1
        each = max(of['three'] - of['one'], 0) / 2 / copies; begin = max(of['one'] - none, 0) / copies - each
        if name == 'body':
            sums += (shares.get('painted', 0) + shares.get('soft', 0)) * (begin + each * shares.get('patches', 0))
            sums += shares.get('lent', 0) * (2 * begin + each * (shares.get('patches', 0) + shares.get('patches taken', 0)))
        else: sums += (1 if name == 'storey' else shares.get('stones', 0)) * (begin + each * shares.get('patches', 0))
    return sums

def pixel_texts(name, text):
    # Stop at the closing brace of main() / of_the_scene() so cut_out()'s appended void main() behind Link stays intact.
    if name == 'storey':
        # What floats before it (soft lights, shades, water on the wall) is a way of its own, as with a body.
        soft = r'if \(form\.z > 5\.5\) \{(.*?)return;\n    \}(.*?\n\})'
        if not re.search(soft, text, flags=re.S): return {'usual': text}
        return {'usual': replaced(text, soft, r'\2'), 'dim': replaced(text, soft, r'\1\n}')}
    if name == 'body':
        soft = lambda t: replaced(t, r'if \(form\.z > 5\.5\) \{.*?return;\n    \}', '')
        leaves = lambda t: replaced(t, r'if \(leaves \|\| tiled\) \{.*?\n    \}\n    if \(special', 'if (special')
        moss = lambda t: replaced(t, r'if \(special > 1\.5 && special < 2\.5\) \{.*?\n    \}\n', '')
        usual = moss(leaves(soft(text)))
        return {'usual': usual, 'leaves': replaced(moss(soft(text)), r'if \(leaves \|\| tiled\)', 'leaves = true; if (true)'), 'tiled': replaced(moss(soft(text)), r'if \(leaves \|\| tiled\)', 'leaves = false; if (true)'),
                'moss': replaced(leaves(soft(text)), r'if \(special > 1\.5 && special < 2\.5\)', 'if (true)'), 'dim': replaced(text, r'if \(form\.z > 5\.5\) \{(.*?)return;\n    \}.*?\n\}', r'\1\n}')}
    def one(plain, level):
        t = re.sub(r'plain = drawn\.w > 1\.5;', f'plain = {plain};', text) if 'plain = drawn.w > 1.5;' in text else text
        t = t.replace('bool lies = face.z >= 0.93;', f'bool lies = {level};')
        return t if level == 'true' else t.replace('face.z > 0.93', 'false')
    # What is level says in the red of `light` whether it is of earth.
    texts = {f'{a} {b}': one('true' if a == 'plain' else 'false', 'true' if b == 'level' else 'false') for a in ('plain', 'drawn') for b in ('level', 'steep')}
    return {**{k: t.replace('light.r > 0.5 &&', 'false &&') for k, t in texts.items()}, 'earth level': texts['drawn level'].replace('light.r > 0.5 &&', 'true &&')}

def pixel_steps(name, shares, of):
    if name == 'storey':
        if 'dim' not in of: return of['usual']
        dim = shares.get('area dim', 0)
        return of['dim'] * dim + of['usual'] * (1 - dim)
    if name == 'body':
        others = {k: shares.get('area ' + k, 0) for k in ('dim', 'leaves', 'tiled', 'moss')}
        return sum(of[k] * v for k, v in others.items()) + of['usual'] * max(1 - sum(others.values()), 0)
    parts = {k: shares.get('area ' + k, 0) for k in of}
    return sum(of[k] * v for k, v in parts.items()) / max(sum(parts.values()), 1e-9) if sum(parts.values()) else max(of.values())

def ask(pairs, folder):
    known = json.load(open(KEPT)) if os.path.exists(KEPT) else {}
    folder = os.path.join(folder, 'settled'); os.makedirs(folder, exist_ok=True)
    wanted = [key for key in pairs if key not in known]
    for at in range(0, len(wanted), 60):
        part = wanted[at:at + 60]
        for key in part:
            open(f'{folder}/{key}.vert', 'w').write(pairs[key][0]); open(f'{folder}/{key}.frag', 'w').write(pairs[key][1])
        for key, one in zip(part, translate([(f'{folder}/{key}.vert', f'{folder}/{key}.frag') for key in part])):
            known[key] = [one.get('FRAGMENT', -1), one.get('POSITION', 0), one.get('VARYING', 0)]
        for key in part: os.remove(f'{folder}/{key}.vert'); os.remove(f'{folder}/{key}.frag')
    if wanted:
        now = json.load(open(KEPT)) if os.path.exists(KEPT) else {}  # somebody else may have asked meanwhile
        fresh = f'{KEPT}.{os.getpid()}'
        with open(fresh, 'w') as file: json.dump({**now, **known}, file)
        os.replace(fresh, KEPT)
    return known

def pictures(path):
    """step → list of (name, target, pixels, corners, steps for a pixel, for a corner)"""
    path = str(path)
    programs, draws, pairs = {}, [], {}
    for line in open(path):
        d = json.loads(line)
        if 'pass' in d: continue
        if 'program' in d: programs[d['program']] = d; continue
        p = programs[d['of']]
        both = [settled(p[kind], d['uniforms']) for kind in ('corner', 'pixel')]
        def note(corner, pixel):
            key = hashlib.sha1('\0'.join((corner, pixel)).encode()).hexdigest()[:16]
            pairs[key] = (corner, pixel)
            return key
        try:
            if (p['name'] in ('body', 'relief', 'storey') or p['name'].startswith('relief (')) and d.get('shares'):
                corners, lit = corner_texts(p['name'], both[0], d['uniforms'])
                parts = pixel_texts(p['name'], both[1])
                draws.append((d, p['name'], ({k: note(t, both[1]) for k, t in corners.items()}, lit, {k: note(both[0], t) for k, t in parts.items()})))
                continue
            if p['name'] == 'plant' and 'cards' in d.get('shares', {}) and CARD in both[0]:
                # A corner is one of the meadow's cards, or one of the net of a tree. Four of each go through the shader together, and only on their own way.
                card, net = both[0][:both[0].index(CARD)] + '    show_card();\n}\n', both[0].replace(CARD, '').replace('void show_card() {', 'void show_card() {}\nvoid not_asked() {')
                draws.append((d, p['name'], {'cards': note(card, both[1]), 'nets': note(net, both[1])}))
                continue
            if p['name'] == 'particles' and d.get('shares'):
                parts = {float(k.split()[1]): replaced(both[1], r'float shape = how\.x,', f'float shape = {k.split()[1]}.0,') for k in d['shares']}
                draws.append((d, p['name'], {k: (note(both[0], t), d['shares'][f'shape {int(k)}']) for k, t in parts.items()}))
                continue
            if p['name'] == 'colours of figures':
                usual = replaced(both[1], r'if \(sum\.a < 0\.5\) \{', 'if (false) {')
                draws.append((d, p['name'], [note(both[0], usual), note(*both)]))
                continue
        except Changed as why:
            if p['name'] not in changed: print(f'mali: the shader "{p["name"]}" has changed ({why}), so all of its ways are counted together, which is too much. tools/mali/steps.py has to follow', file=sys.stderr)
            changed.add(p['name'])
        draws.append((d, p['name'], note(*both)))
    known = ask(pairs, os.path.dirname(path))
    result = collections.defaultdict(list)
    for d, name, key in draws:
        if isinstance(key, tuple):
            corners, lit, parts = key
            place = known[corners['none']][1]
            corner = place + d['shares'].get('in', 1) * corner_steps(name, d['shares'], {k: known[one][2] for k, one in corners.items()}, lit)
            pixel = pixel_steps(name, d['shares'], {k: known[one][0] for k, one in parts.items()})
            if min(known[one][0] for one in [*corners.values(), *parts.values()]) < 0: print('no answer for', name); continue
            result[d['step']].append((name, d['target'], d['pixels'], d['corners'], pixel, corner))
            continue
        if isinstance(key, dict) and 'cards' in key:
            # As for bodies: what lies outside of the picture is only asked for its place.
            s = d['shares']; pixel, card, card_rest = known[key['cards']]; _, net, net_rest = known[key['nets']]
            corner = s['cards'] * card + s['cards in'] * card_rest + (1 - s['cards']) * net + s['nets in'] * net_rest
            result[d['step']].append((name, d['target'], d['pixels'], d['corners'], pixel, corner))
            continue
        if isinstance(key, dict):
            pixel = sum(known[one][0] * share for one, share in key.values()); place, rest = known[next(iter(key.values()))[0]][1:]
            result[d['step']].append((name, d['target'], d['pixels'], d['corners'], pixel, place + rest))
            continue
        if isinstance(key, list):
            # How many reads it had says what its pixels were: 1 for an empty one, 18 for most, 42 where more than a line is black.
            pixel, place, rest = known[key[0]]; far = known[key[1]][0]; reads = d['reads'] / max(d['pixels'], 1)
            much, more = min(max(reads - 1, 0) / 17, 1), max(reads - 18, 0) / 24
            result[d['step']].append((name, d['target'], d['pixels'], d['corners'], EMPTY + (pixel - EMPTY) * much + (far - pixel) * more, place + rest))
            continue
        pixel, place, rest = known[key]
        if pixel < 0: print('no answer for', name); continue
        if 'TexColor.a == 0.0' in programs[d['of']]['pixel'] and not d['uniforms'].get('PaletteStatus', [[0]])[0][0] and d['pixels']:
            full = max(min(d['reads'] - d['pixels'], d['pixels']), 0)  # the others are empty and end at once
            pixel = (full * pixel + (d['pixels'] - full) * EMPTY) / d['pixels']
        result[d['step']].append((name, d['target'], d['pixels'], d['corners'], pixel, place + rest))
    return result

def steps(draws): return sum(p * a for _, _, p, _, a, _ in draws) / 1e6, sum(c * b for _, _, _, c, _, b in draws) / 1e6

# Mali-G31 (Bifrost v7) uses 16x16 tiles for RGBA8 (Mesa src/panfrost/lib/pan_fb.c: pan_select_fb_tile_size).
# A pass whose first command is not a full-surface color clear preloads the tile-aligned bounding box of its
# viewport/scissor draws (src/gallium/drivers/panfrost/pan_job.c: panfrost_batch_to_fb_info / panfrost_batch_union_scissor;
# src/mesa/state_tracker/st_cb_clear.c: is_scissor_enabled / clear_with_quad).
TILE = 16

def pass_loaded(one):
    if one['cleared'] or one['target'] == 0: return 0
    x0, y0, x1, y1 = one['box']
    if x1 <= x0 or y1 <= y0: return 0
    tx0, ty0 = (x0 // TILE) * TILE, (y0 // TILE) * TILE
    tx1, ty1 = min(((x1 + TILE - 1) // TILE) * TILE, one['width']), min(((y1 + TILE - 1) // TILE) * TILE, one['height'])
    return max(tx1 - tx0, 0) * max(ty1 - ty0, 0)

def passes(path):
    """step -> list of target pass dicts recorded in the JSONL."""
    result = collections.defaultdict(list)
    for line in open(path):
        d = json.loads(line)
        if 'pass' in d: result[d['step']].append(d)
    return result

def loaded(step_passes):
    return sum(pass_loaded(one) for one in step_passes)
