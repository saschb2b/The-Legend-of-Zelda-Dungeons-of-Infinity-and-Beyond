"""A built figure, kept in build/hero/kept until one of the sources changes."""
import hashlib
import importlib
import pathlib
import pickle

HERE = pathlib.Path(__file__).parent
KEPT = HERE.parents[3] / 'build/hero/kept'


def made(hero, pose):
    sources = ['ways', 'cut', 'sculpt', 'ears', 'hands', 'head', 'faces', 'sewing', 'hair', 'looks', 'person', 'body', hero] + [name for name in (f'{hero}_gear',) if (HERE / f'{name}.py').exists()]
    own = hashlib.sha1(b''.join((HERE / f'{name}.py').read_bytes() for name in sources)).hexdigest()[:12]
    path = KEPT / f'{hero}-{pose}.pickle'
    if path.exists():
        mark, cut = pickle.loads(path.read_bytes())
        if mark == own:
            cut.hero = hero
            return cut
    cut = importlib.import_module(hero).build(pose)
    KEPT.mkdir(parents=True, exist_ok=True)
    path.write_bytes(pickle.dumps((own, cut)))
    cut.hero = hero
    return cut
