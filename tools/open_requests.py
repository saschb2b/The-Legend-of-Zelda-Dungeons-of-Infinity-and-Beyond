"""All open requests in one look: what went in, what merges by itself, what is red, what git cannot join any more, and what nobody has armed.

It asks GitHub with `gh`, writes nothing and takes some seconds. Before a freeze somebody looks every fifteen minutes (skill `finish`)."""
import json
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

from shared import ROOT, Problem, git

FIELDS = 'number,title,isDraft,headRefOid,autoMergeRequest,statusCheckRollup'
BAD = ('FAILURE', 'TIMED_OUT', 'CANCELLED', 'ERROR', 'ACTION_REQUIRED')
RUNS = ('IN_PROGRESS', 'QUEUED', 'PENDING', 'WAITING', 'REQUESTED', 'EXPECTED', '')
GATE = 'CI gate'


def asked():
    try:
        done = subprocess.run(['gh', 'pr', 'list', '--state', 'open', '--limit', '100', '--json', FIELDS], cwd=ROOT, capture_output=True, text=True, timeout=60)
    except (OSError, subprocess.TimeoutExpired) as wrong:
        raise Problem(f'GitHub did not answer: {wrong}')
    if done.returncode:
        raise Problem(f'GitHub did not answer: {done.stderr.strip()}')
    return json.loads(done.stdout)


def newest(checks):
    """How each check went the last time that it ran. A job that was stopped before it had a name still has the words of the workflow for it."""
    last = {}
    for check in checks or []:
        name, began = check.get('name') or check.get('context') or '', check.get('startedAt') or ''
        if not name.startswith('github.event') and (name not in last or began >= last[name][0]):
            last[name] = began, check.get('conclusion') or check.get('status') or check.get('state') or ''
    return {name: how for name, (_, how) in last.items()}


def clash(commit):
    """The files that git cannot join with main."""
    done = subprocess.run(['git', '-C', str(ROOT), 'merge-tree', '--write-tree', '--name-only', '--no-messages', 'origin/main', commit], capture_output=True, text=True)
    return done.stdout.splitlines()[1:] if done.returncode == 1 else []


def judged(request, files):
    """(is it all right?, the words about it)"""
    checks, draft, armed = newest(request['statusCheckRollup']), request['isDraft'], bool(request['autoMergeRequest'])
    red, runs = [name for name, how in checks.items() if how in BAD], [name for name, how in checks.items() if how in RUNS]
    said = [word for word, there in (('red: ' + ', '.join(red), red), ('meets main in ' + ', '.join(files), files),
                                     ('finished and not armed', not draft and not armed),
                                     (f'its full checks never ran: gh pr update-branch {request["number"]}', not draft and not runs and not red and GATE not in checks)) if there]
    if said:
        return False, [*said, 'checks run'] if runs else said
    return True, [('is worked on' if draft else 'merges by itself') + (', checks run' if runs else '')]


def gone_in(since):
    """The requests that main has got since then, the newest first."""
    titles = git('log', '--first-parent', '--merges', f'--since={since}', '--format=%s', 'origin/main').splitlines()
    return [found[0] for title in titles if (found := re.search(r'#\d+', title))]


def main(since='midnight'):
    git('fetch', '--quiet', 'origin')
    found = asked()
    with ThreadPoolExecutor(8) as pool:
        clashes = list(pool.map(clash, [request['headRefOid'] for request in found]))
    lines = sorted((*judged(request, files), request['number'], request['title']) for request, files in zip(found, clashes))
    print(f'main since {since}: ' + (' '.join(gone_in(since)) or 'nothing'))
    for right, said, number, title in lines:
        print(f'{"  " if right else "! "}#{number:<4} {"; ".join(said)}  ({title[:60]})')
    return 0
