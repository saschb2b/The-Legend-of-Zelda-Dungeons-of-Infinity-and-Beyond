"""What is not yet as it should be with the bodies, in two lists that only get shorter: engine/tests/known_bodies.h says which are open or hover, and
engine/tests/known_meshes.h how much of the form of each is above a limit. The small tests catalogue_bodies and catalogue_meshes say who is better than that, and
`beyond.py bodies --mended` writes both lists from what the library says. So a merge of two that have both shortened them is easy: take either file, and let it
do the rest. Whoever brings the work of several people together calls `--renew`: that also writes down what has risen, and says so."""
import re
import textwrap

from shared import ROOT, Problem, note_down

LISTS = ROOT / 'engine/tests/known_bodies.h'
BEGIN, END = 'kKnown[kRules] = {\n', '};\n'
ONE = re.compile(r' {4}// (.+)\.\n((?: {4}".*",?\n)+)')  # what is wrong, and who has that
MESHES = ROOT / 'engine/tests/known_meshes.h'
BEGIN_MESHES = 'kKnownMeshes[] = {\n'
MESH = re.compile(r' {4}\{"(.+?)", \{"(.*?)", "(.*?)"\}\},\n')
WIDE = 140


def inner(text, begin):
    """The file before its list, the list, and the file behind it"""
    before, rest = text.split(begin)
    lists, after = rest.split(END, 1)
    return before + begin, lists, END + after


def refuse(path):
    raise Problem(f'{path} has something else in it than its list. After a merge take one of the two: git checkout --ours {path.relative_to(ROOT)}')


# --- Open, hovering … -----------------------------------------------------------------------------------------------------

def shorter(text, right, names):
    """The file without those that are `right` now, (name, what was wrong) in small letters, and without those that are not among all `names` any more. And how
    many that were."""
    before, lists, after = inner(text, BEGIN)
    found = ONE.findall(lists)
    if '<<<<<<<' in text or not found or ONE.sub('', lists).strip():
        refuse(LISTS)
    many, out = 0, ''
    for wrong, known in found:
        known, areas = {*' '.join(re.findall(r'"(.*?)"', known)).split()}, {}
        left = {name for name in known if name in names and (name, wrong.lower()) not in right}
        many += len(known) - len(left)
        for name in sorted(left):
            areas.setdefault(name.split('/')[0], []).append(name)
        # Every area begins on a line of its own, so that two who mend different ones do not meet.
        lines = [line for here in areas.values() for line in textwrap.wrap(' '.join(here), WIDE, break_on_hyphens=False, break_long_words=False)] or ['']
        out += f'    // {wrong}.\n' + ' "\n'.join(f'    "{line}' for line in lines) + '",\n'
    return before + out + after, many


def right_now(kinds, rules):
    """(name, what was wrong) of all that are clearly right in every state. The test asks for the same."""
    return {(name, wrong.lower()) for name, states in kinds.items() for number, (wrong, _, clearly) in enumerate(rules) if max(state['judged'][number] for state in states) <= clearly}


# --- How clean a form is --------------------------------------------------------------------------------------------------

def read_meshes(text):
    """{name: ({number: how many}, the same for the far level)}"""
    _, lists, _ = inner(text, BEGIN_MESHES)
    if '<<<<<<<' in text or MESH.sub('', lists).strip():
        refuse(MESHES)
    return {name: tuple({word: int(count) for word, count in zip(level.split()[::2], level.split()[1::2])} for level in levels) for name, *levels in MESH.findall(lists)}


def write_meshes(text, known):
    before, _, after = inner(text, BEGIN_MESHES)
    lines = (', '.join(f'"{" ".join(f"{word} {count}" for word, count in level.items())}"' for level in known[name]) for name in sorted(known))
    return before + ''.join(f'    {{"{name}", {{{line}}}}},\n' for name, line in zip(sorted(known), lines)) + after


def above(states, limits):
    """What of a body is above a limit, in the worst of its states: ({number: how many}, the same for the far level)"""
    return tuple({name: most for at, (name, *_) in enumerate(limits)
                  if (most := max((state['meshes'][level]['counts'][at] for state in states if state['meshes'][level]['numbers'][at] > state['meshes'][level]['most'][at]), default=0))} for level in (0, 1))


def lowered(known, kinds, limits):
    """The list as it should be now: no number is higher than before. A new body comes onto it, but not with something that needs no judgement."""
    plain, out = {name for name, _, is_plain in limits if is_plain}, {}
    for name, states in kinds.items():
        now, was = above(states, limits), known.get(name)
        out[name] = tuple({word: min(count, was[level][word]) if was else count for word, count in now[level].items() if (word in was[level] if was else word not in plain)} for level in (0, 1))
    return out


def risen(known, kinds, limits):
    """{(name, level, number): how many} of what is refused by the small test catalogue_meshes, which has the same rule: more than its limit and its list allow, and
    more than the last digits of a compiler can make of it"""
    found = {}
    for name, states in kinds.items():
        for level, was in enumerate(known.get(name, ())):
            for mesh in (state['meshes'][level] for state in states):
                for (word, *_), count, share, most in zip(limits, mesh['counts'], mesh['numbers'], mesh['most']):
                    fine = max(count * most / share, was.get(word, 0)) if share > most else count
                    if count > fine + (0 if word in ('fans', 'floating') else max(2, fine * 0.05)):
                        found[name, level, word] = max(found.get((name, level, word), 0), count)
    return found


def renewed(known, kinds, limits):
    """The list as the library is now, whatever has risen, and what there is to say about that"""
    now, told = lowered(known, kinds, limits), []
    for (name, level, word), count in sorted(risen(known, kinds, limits).items()):
        told.append(f'rises: {name}, {("near", "far")[level]}: {word} {known[name][level].get(word, 0)} -> {count}')
        now[name][level][word] = count
    for name in sorted({*kinds} - {*known}):
        now[name] = above(kinds[name], limits)
        told.append(f'new: {name}')
    told += [f'gone: {name}' for name in sorted({*known} - {*kinds})]
    return {name: tuple({word: level[word] for word, *_ in limits if word in level} for level in levels) for name, levels in now.items()}, told


def unlisted(text, kinds, rules):
    """What is open or hovers and is not on the list. It has to be mended: nothing new comes onto that one."""
    lists = {wrong.lower(): {*' '.join(re.findall(r'"(.*?)"', known)).split()} for wrong, known in ONE.findall(inner(text, BEGIN)[1])}
    return [f'has to be mended: {name}: {wrong} ({most:.1f}, at most {limit})' for number, (wrong, limit, clearly) in enumerate(rules) for name, states in sorted(kinds.items())
            if (most := max(state['judged'][number] for state in states)) > 2 * limit - clearly and name not in lists.get(wrong.lower(), ())]


def note_mesh(name, states, limits):
    """The numbers of one body as they are now, also if some are higher: somebody has said why (beyond.py bodies --done)."""
    text = MESHES.read_text()
    note_down(MESHES, write_meshes(text, read_meshes(text) | {name: above(states, limits)}))


# --------------------------------------------------------------------------------------------------------------------------

def mended(all_of_it=False):
    """Both lists as they should be now. With `all_of_it` also what has become worse, for whoever has to find a reason for it."""
    import bodies  # which asks this file
    told = bodies.listed()
    kinds = {name: [state for state in states if state['faces']] for name, states in bodies.by_name(told['bodies'])}
    text, many = shorter(LISTS.read_text(), right_now(kinds, told['rules']), kinds)
    note_down(LISTS, text)
    text = MESHES.read_text()
    known = read_meshes(text)
    now, said = renewed(known, kinds, told['limits']) if all_of_it else (lowered(known, kinds, told['limits']), [])
    note_down(MESHES, write_meshes(text, now))
    if all_of_it:
        said += unlisted(LISTS.read_text(), kinds, told['rules'])
        print(*said or ['Nothing is worse than the lists say.'], sep='\n')
    fallen = sum(max(count - level.get(word, 0), 0) for name, levels in now.items() if name in known for was, level in zip(known[name], levels) for word, count in was.items())
    print(f'{many} taken off {LISTS.relative_to(ROOT)}.', f'{fallen} faults less in {MESHES.relative_to(ROOT)}, {sum(levels == ({}, {}) for levels in now.values())} of {len(now)} bodies keep every limit in both levels.',
          'Whether nothing has become worse say the small tests: tools/beyond.py tests catalogue', sep='\n')
    return 0
