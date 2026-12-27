"""beyond.py clean: what earlier work has left that a command makes again. It says so, and removes it only with --remove.

Recordings, saves, notes and whatever no tool here has made stay: nobody can make them a second time."""
import fnmatch
import os
import shutil
import subprocess
import time
from pathlib import Path

from before import KEPT
from shared import ROOT, git, shared

PLAYED = ('scenes', 'pairs', 'gallery*', 'world', 'tell', 'bodies', 'find', 'same', 'twice', 'rules', 'cost', 'tour', 'tests', 'check', 'strict*')  # what the tools put into build/,
COMPILED = ('CMake*', 'cmake_install.cmake', 'compile_commands.json', '*.ninja', '.ninja*', '*.a', 'beyond*', 'test_*', 'scripts', 'stage', 'before.txt',
            'build.txt', 'built.json', 'folder*')  # and what the builds do


def ask(tree, *words):
    """What git answers in a checkout, or None if it cannot."""
    done = subprocess.run(['git', '-C', str(tree), '--no-optional-locks', *words], capture_output=True, text=True)
    return done.stdout.rstrip('\n') if done.returncode == 0 else None


def known(name, patterns):
    return any(fnmatch.fnmatch(name, pattern) for pattern in patterns)


def last_used(folder, depth):
    """The latest time at which something changed in the upper levels of a folder."""
    times, level = [folder.lstat().st_mtime], [folder]
    for _ in range(depth):
        level = [entry for above in level if above.is_dir() and not above.is_symlink() for entry in above.iterdir()]
        times += [entry.lstat().st_mtime for entry in level]
    return max(times)


def only_there(tree):
    """What lies in a checkout that neither git nor a tool can make again, or None if git cannot say."""
    told = ask(tree, 'status', '--porcelain=v2', '--ignored=matching')
    if told is None:
        return None
    found = []
    for kind, _, name in (line.partition(' ') for line in told.splitlines()):
        if kind != '!':
            found.append(name.split(' ')[-1])
        elif name == 'build/':
            found += [f'build/{entry.name}' for entry in (tree / 'build').iterdir() if not known(entry.name, PLAYED + COMPILED)]
        elif not name.endswith('__pycache__/'):
            found.append(name)
    return sorted(found)


def why_it_stays(tree, words, others):
    """The reason why a checkout is not removed, or nothing if all of it can be made again and nobody has used it for a while."""
    if 'locked' in words:
        return 'it is locked'
    if any(tree in other.parents for other in others):
        return 'another checkout lies in it'
    if ask(tree, 'merge-base', '--is-ancestor', 'HEAD', 'origin/main') is None:
        return f'{ask(tree, "rev-list", "--count", "origin/main..HEAD") or "some"} commits that are not in origin/main'
    own, folder = only_there(tree), ask(tree, 'rev-parse', '--absolute-git-dir')
    if own is None or not folder:
        return 'git cannot read it'
    if own:
        return f'only there: {", ".join(own[:4])}' + (f' and {len(own) - 4} more' if len(own) > 4 else '')
    times = [last_used(tree, 1), last_used(Path(folder), 1), *([last_used(tree / 'build', 2)] if (tree / 'build').is_dir() else [])]
    return 'somebody has used it lately' if time.time() - max(times) < KEPT else ''


def look(root=ROOT, common=None):
    """What can go: (folder, what it is, whether it is a checkout, its branch). And what stays: (folder, why), or no reason if no tool here
    knows it."""
    common, goes, stays = common or shared(), [], []
    lists = [dict(line.partition(' ')[::2] for line in part.splitlines()) for part in (ask(root, 'worktree', 'list', '--porcelain') or '').split('\n\n') if part]
    trees = [Path(words['worktree']) for words in lists]
    for words, tree in list(zip(lists, trees))[1:]:  # the first is the clone itself
        if tree != root and tree.is_dir():
            reason = why_it_stays(tree, words, trees)
            if reason:
                stays.append((tree, reason))
            else:
                goes.append((tree, 'a checkout whose work is in origin/main', True, words.get('branch', '').removeprefix('refs/heads/')))

    def old(folder):
        return [entry for entry in sorted(folder.iterdir()) if entry.is_dir() and not entry.is_symlink() and time.time() - last_used(entry, 1) > KEPT] if folder.is_dir() else []

    goes += [(entry, 'made by the tools', False, '') for entry in old(root / 'build') if known(entry.name, PLAYED) and entry.name != 'scenes']
    goes += [(entry, 'an earlier scene', False, '') for entry in old(root / 'build/scenes')]
    goes += [(entry, 'the program before a change', False, '') for entry in old(common / 'before')]
    goes += [(entry, 'flat pictures of all rooms', False, '') for entry in old(common / 'flat')]
    if trees and (trees[0] / '.build').is_dir():
        stays += [(entry, '') for entry in sorted((trees[0] / '.build').iterdir()) if entry != common and not any(entry in (tree, *tree.parents) for tree in trees)]
    return goes, stays


def remove(folder, is_checkout, branch, root=ROOT):
    """Git itself refuses to remove a checkout with work in it, or a branch that is not merged. Gives back what it says then."""
    if not is_checkout:
        shutil.rmtree(folder)
        return ''
    done = subprocess.run(['git', '-C', str(root), 'worktree', 'remove', str(folder)], capture_output=True, text=True)
    if not done.returncode and branch:
        git('branch', '-d', branch, tree=root)
    return done.stderr.strip()


def main(really):
    goes, stays = look()
    if goes:
        print('Removes what a command makes again:' if really else 'A command makes these again, and nobody has used them for two days:')
    whole = 0
    for folder, what, is_checkout, branch in goes:
        much = int(subprocess.run(['du', '-sk', str(folder)], capture_output=True, text=True).stdout.split()[0]) / 1024
        whole += much
        wrong = remove(folder, is_checkout, branch) if really else ''
        print(f'{much:7.0f} MB  {os.path.relpath(folder, ROOT)}  {what}' + (f', branch {branch}' if branch else '') + (f'. It stays: {wrong}' if wrong else ''))
    print(f'{whole:7.0f} MB in all.' + (' `clean --remove` removes them.' if goes and not really else ''))
    reasons = [f'  {os.path.relpath(folder, ROOT)}: {why}' for folder, why in stays if why]
    if reasons:
        print('These checkouts stay:', *reasons, sep='\n')
    unknown = [folder.name for folder, why in stays if not why]
    if unknown:
        print(f'No tool here has made these in {stays[-1][0].parent}, so they stay. Name to the owner what nobody seems to need:\n  {", ".join(unknown)}')
