"""What a release asks of GitHub with its program gh: the runs of a workflow, and the files that they leave."""
import json
import shutil
import subprocess
import time

import shared
import systems
from shared import ROOT, Problem

RIGHT, NOT_BEGUN = ('success', 'skipped'), ('queued', 'waiting', 'pending', 'requested')  # the ends and the states of a job
# A release does not wait for these. GitHub seldom has a Mac with Apple's processor, and in the Simulator the app for iPhone and iPad plays for up to an hour
TRIALS = ('mac-arm', 'simulator')


def github(*words):
    if not shutil.which('gh'):
        raise Problem('This needs gh, the program of GitHub (cli.github.com), and somebody who has logged in with it.')
    done = subprocess.run(['gh', *map(str, words)], cwd=ROOT, capture_output=True, text=True)
    if done.returncode:
        raise Problem(f'gh {" ".join(map(str, words[:2]))}: {done.stderr.strip()}')
    return done.stdout.strip()


def run_of(workflow, *where, older=None, tries=40):
    """The newest run of a workflow there that is not the OLDER one, or nothing. GitHub needs a moment before it begins."""
    for left in range(tries, 0, -1):
        found = json.loads(github('run', 'list', '--workflow', workflow, *where, '--limit', 1, '--json', 'databaseId,url') or '[]')
        if found and found[0] != older:
            return found[0]
        time.sleep(3 if left > 1 else 0)
    return None


def optional_job(name):
    return (name in ('mac', 'iphone', 'mac-arm', 'add-mac', 'add-iphone', *systems.HOMEBREW)
            or name in {f'add-{system}' for system in systems.HOMEBREW} or name.startswith('simulator ('))


def only_optional_jobs(jobs):
    """The gate has passed and only optional builds and trials remain or failed."""
    return (any(job['name'] == 'CI gate' and job['conclusion'] == 'success' for job in jobs)
            and any(job['conclusion'] not in RIGHT for job in jobs)
            and all(job['conclusion'] in RIGHT or optional_job(job['name']) for job in jobs))


def ended(run, needed=True, enough=lambda jobs: False):
    """Waits for a run, or until its jobs are ENOUGH, and gives back those that are not right or have not begun, and the trials that still run. If it has ended and
    more than a trial is not right, that is a problem where it is NEEDED."""
    if not run:
        raise Problem('GitHub has no run for this.')
    shared.say(f'waits for {run["url"]}')
    misses = 0
    while True:
        try:
            now, misses = json.loads(github('run', 'view', run['databaseId'], '--json', 'status,conclusion,jobs')), 0
            if now['status'] == 'completed' or enough(now['jobs']):
                break
        except Problem:  # the net can be gone for some minutes of that hour
            misses += 1
            if misses > 10:
                raise
        time.sleep(45)
    wrong = [f'{job["name"]}: {job["conclusion"] or ("not begun" if job.get("status") in NOT_BEGUN else "still running")}' for job in now['jobs']
             if job['conclusion'] not in (*RIGHT, '') or job.get('status') in NOT_BEGUN or not job['conclusion'] and optional_job(job['name'])]
    if needed and now['status'] == 'completed' and now['conclusion'] != 'success' and not enough(now['jobs']) and not (wrong and all(job.startswith(TRIALS) for job in wrong)):
        raise Problem('\n'.join([f'GitHub finds mistakes, {run["url"]}', *wrong]))
    return wrong


def fetched(folder, *words):
    """The files that gh downloads with these words. The folder is there with all of them or not at all."""
    part = folder.with_name(folder.name + '.part')
    shutil.rmtree(part, ignore_errors=True)
    part.parent.mkdir(parents=True, exist_ok=True)
    github(*words, '--dir', part)
    shutil.rmtree(folder, ignore_errors=True)
    part.rename(folder)
    return folder
