"""The program as it was before the changes of a checkout, for pictures side by side. It is built once for all checkouts."""
import io
import os
import shutil
import subprocess
import tarfile
import time

from changes import base
from shared import ROOT, Problem, build, git, lock, shared

KEPT = 24 * 3600  # seconds after which nobody is believed to need one any more. Each takes 150 MB and more


def files(given=None):
    """The folder with engine/ and game/ of the commit with which the work here began, or of the one that is named."""
    commit = git('rev-parse', '--verify', '--quiet', f'{given}^{{commit}}') if given else base()
    if not commit:
        raise Problem(f'git knows no {given}.')
    folder = shared() / 'before'
    tree = folder / commit[:12]
    with lock('before'):
        for old in folder.glob('*'):
            if old != tree and time.time() - old.stat().st_mtime > KEPT:
                shutil.rmtree(old)
        if not (tree / 'game').is_dir():
            packed = subprocess.run(['git', '-C', str(ROOT), 'archive', commit, 'engine', 'game'], stdout=subprocess.PIPE)
            if packed.returncode:
                raise Problem(f'{commit[:9]} has no engine/ and game/ to compare with.')
            with tarfile.open(fileobj=io.BytesIO(packed.stdout)) as archive:
                archive.extractall(tree, filter='data')
            if not (tree / 'engine/tools/scene.py').is_file():  # from before the staging tools: it borrows today's
                for name in ('scene.py', 'stage.py'):
                    shutil.copy(ROOT / 'engine/tools' / name, tree / 'engine/tools')
                shutil.copytree(ROOT / 'engine/tools/stage', tree / 'engine/tools/stage', ignore=shutil.ignore_patterns('scripts'))
        os.utime(tree)
    return tree


def program(given=None):
    """The same with its program, in build/"""
    tree = files(given)
    build(tree=tree)
    return tree
