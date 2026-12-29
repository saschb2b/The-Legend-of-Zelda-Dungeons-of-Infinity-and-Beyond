"""Is this checkout on the newest main? What is judged or shown on an older one is wrong from the start.

  fresh            what main has that is missing here, since when, and in which files both sides have written
  fresh merge      brings it in. What git cannot join stays open in those files, for whoever works here to solve
  fresh stamp      one line for below a picture: which commit made it, and whether that was the newest state

It is main as it is on GitHub, fetched if there is a network. `git config beyond.common NAME` names another state for a while, for one branch it is
`git config branch.NAME.follows NAME`."""
import subprocess
import time

from shared import ROOT, Problem, git


def common(branch):
    """The name and the commit of what this branch follows."""
    name = branch and git('config', f'branch.{branch}.follows') or git('config', 'beyond.common') or 'origin/main'
    if name.startswith('origin/'):
        git('fetch', '--quiet', 'origin', name.removeprefix('origin/'))  # without a network it is what was here last
    commit = git('rev-parse', '--verify', '--quiet', f'{name}^{{commit}}')
    if not commit:
        raise Problem(f'git knows no {name}.')
    return name, commit


def missing(commit):
    """The steps of that state that are not here: (when, title), the oldest first."""
    steps = git('log', '--first-parent', '--reverse', '--format=%ct\t%s', f'HEAD..{commit}').splitlines()
    return [(int(seconds), title) for seconds, _, title in (step.partition('\t') for step in steps)]


def meeting(commit):
    """The files that git cannot join by itself."""
    done = subprocess.run(['git', '-C', str(ROOT), 'merge-tree', '--write-tree', '--name-only', '--no-messages', 'HEAD', commit], capture_output=True, text=True)
    return done.stdout.splitlines()[1:] if done.returncode == 1 else []


def few(names, most=6):
    return ', '.join(names[:most]) + (f' and {len(names) - most} more' if len(names) > most else '')


def main(what='', until=None, reason=None):
    hold = ROOT / 'build/fresh-hold'
    if what == 'hold':
        try:
            end = time.mktime(time.strptime(time.strftime('%Y-%m-%d ') + (until or ''), '%Y-%m-%d %H:%M'))
        except ValueError:
            raise Problem('Use fresh hold HH:MM "what you are comparing".')
        if not reason or end <= time.time():
            raise Problem('Name a later time today and the reason for the hold.')
        hold.parent.mkdir(parents=True, exist_ok=True)
        hold.write_text(f'{end} {reason}')
        print(f'Merges paused until {until} for {reason}.')
        return 0
    if until or reason:
        raise Problem('Only fresh hold takes a time and reason.')
    if what == 'free':
        hold.unlink(missing_ok=True)
        return 0
    if what == 'merge' and hold.exists():
        end, _, why = hold.read_text().partition(' ')
        if float(end) > time.time():
            raise Problem(f'Merges paused for {why}. Use fresh free after the comparison.')
        hold.unlink()
    branch = git('branch', '--show-current')
    name, commit = common(branch)
    here, lost = f'{branch or "no branch"} {git("log", "-1", "--format=%h")}', missing(commit)
    if not lost:
        print(f'{here}, on the newest state of {name}')
        return 0
    since = time.strftime('%d %B, %H:%M', time.localtime(lost[0][0])).lstrip('0')
    if what == 'stamp':
        print(f'{here}, OLD: {name} has gone on since {since}')
        return 1
    if what == 'merge':
        if git('status', '--porcelain', '--untracked-files=no'):
            raise Problem('There is work that is not committed. Commit it first, then this brings in the rest.')
        done = subprocess.run(['git', '-C', str(ROOT), 'merge', '--no-ff', '-m', f'Merge {name} into {branch or "this"}', commit], capture_output=True, text=True)
        if done.returncode == 0:
            print(f'{len(lost)} steps of {name} are here now, the last one: {lost[-1][1][:100]}. Build before you go on.')
            return 0
        open_ones = git('diff', '--name-only', '--diff-filter=U').splitlines()
        print(f'Both sides have written in {few(open_ones)}. Keep what each of them wanted, then `git add` and `git commit --no-edit`, and build.' if open_ones else done.stderr.strip())
        return 1
    print(f'OLD since {since}. Not here from {name}: {few([title[:80] for _, title in reversed(lost)], 4)}.')
    both = meeting(commit)
    print(f'Both sides have written in {few(both)}: `fresh merge` leaves them open for you.' if both else '`fresh merge` brings it in, nothing meets.')
    return 1
