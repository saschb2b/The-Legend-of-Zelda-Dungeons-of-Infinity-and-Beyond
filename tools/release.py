"""beyond.py release STEP VERSION: from a state of the game to a version that its players find.

What is particular to a version lies in .build/release/VERSION: page.md is the page for players, plan.toml says which pictures it needs and which commit takes
which files. Everything else is the same for each of them. docs/TESTING.md has the reasons, the skill `release` what somebody has to look at."""
import datetime
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import changelog
import release_notes
import shared
import trials
import workflows
import xbox
from release_plan import Release, as_published, begin, differ, file_of, git, holds, lacks, looked_through, shares, text, too_large, unseen
from shared import BUILD, ROOT, Problem, near

HELP = '''From a state of the game to a version that its players find. Every step can run again, says what it has done and which one is next. What others can see
needs --publish. Without it a step only says what it would do there. `tag,files,try` does several, one after the other. Whatever waits for GitHub can take an hour.

  ahead     joins numbered pull requests locally in the given order, without changing your checkout
  plan      makes the folder .build/release/VERSION with a plan and a page out of the entries of changelog.d, and says what these still lack
  check     lets GitHub build this state and start it on every system, before anybody cuts it (--publish)
  pictures  plays the scenes of the plan for its pictures and films, where it says so with the version before beside them. NAMES: only these
  cut       the commits by area and the one of the release, and the words of its pull request, which --publish opens
  tag       waits for the checks of the merged release, except for Apple jobs, and tags it (--publish)
  files     fetches the packages of the tag. With --publish asks GitHub to assemble them without waiting for Apple
  try       uses them as their players do, on every system that this PC has. NAMES: only these of sums, signature, mac-zip, xbox, linux, old-saves, setup, switch, android
  publish   the release on GitHub, the website as a visitor finds it, and the update from the version before (--publish)
  mac       adds the late Mac disk image and ZIP and updates the checksums, page and website (--publish)
  back      merges what the release has changed into the branch that is checked out here, with adventures of this version for the tests of the next ones'''

READ = ('tests.host.test_changelog', 'tests.host.test_harness', 'tests.host.test_website', 'tests.platforms.test_site')  # the tests that read what a release changes


def ahead(it):
    """Keep the candidate reachable so that a later checkout can compare its tree with main."""
    if not it.given.names or not all(re.fullmatch('[1-9][0-9]*', n) for n in it.given.names):
        raise Problem('Give the pull request numbers after the version, in merge order.')
    git('fetch', '-q', 'origin', 'main')
    commit = git('rev-parse', 'origin/main')
    for number in it.given.names:
        git('fetch', '-q', 'origin', f'refs/pull/{number}/head')
        head = git('rev-parse', 'FETCH_HEAD')
        if not holds('merge-base', '--is-ancestor', head, commit):
            tree = git('merge-tree', '--write-tree', commit, head)
            commit = git('commit-tree', tree, '-p', commit, '-p', head, '-m', f'Try #{number} for {it.version}')
    ref = f'refs/release-tests/{it.version}'
    git('update-ref', ref, commit)
    it.next = 'check the combined game, then compare it with main'
    return [f'{ref} is {commit}', f'git switch --detach {commit}', f'After the merges: git fetch origin main && git diff --exit-code {commit} origin/main']


def has_main(it):
    git('fetch', '-q', 'origin', 'main')
    if not holds('merge-base', '--is-ancestor', 'origin/main', it.state):
        raise Problem('origin/main has something that this state has not. Merge it first (skill `parts`).')


def plan(it):
    git('fetch', '-q', 'origin', 'main')
    made = begin(it)
    need, look = lacks(it)
    it.next = 'plan again, when that is written' if need else ''
    return [f'{near(it.place)} has {" and ".join(made)} now' if made else f'{near(it.place)} is complete' if not need else f'{near(it.place)} is not complete', *need, *look,
            *([] if it.is_pre else [f'Its page tells everything since the last release, not only since {it.plan["before"]}.'])]


def check(it):
    has_main(it)
    said, name = [*unseen(it), *looked_through(it)], git('log', '-1', '--format=%h %s', it.state)
    if not it.given.publish:
        it.next = 'check --publish, or pictures'
        return [f'would let GitHub check {name}, with {len(differ("origin/main", it.state))} files that are not as in main', *said]
    # One commit with exactly its files on top of main, on a branch that goes again
    branch = f'check-{it.version}-{datetime.datetime.now():%m%d-%H%M}'
    commit = git('commit-tree', f'{it.state}^{{tree}}', '-p', 'origin/main', '-m', f'A state of {it.version} for the checks on every system')
    git('push', '-q', 'origin', f'{commit}:refs/heads/{branch}')
    try:
        workflows.github('workflow', 'run', 'ci.yml', '--ref', branch)
        run = workflows.run_of('ci.yml', '--branch', branch)
        wrong = workflows.ended(run, enough=workflows.only_optional_jobs)
    finally:
        git('push', '-q', 'origin', '--delete', branch)
    return [f'GitHub takes {name} on every system, {run["url"]}', *(f'but {job}' for job in wrong)]


def as_a_picture(words):
    """The options of a shot with those that nearly every picture needs"""
    from rooms import ORDINARY
    own = words[:words.index('--')] if '--' in words else words
    more = [word for option, value in (('--size', '1280x960'), ('--quality', '4')) if option not in own for word in (option, value)]
    return more + ([] if any(re.match(r'\d+ day ', word) for word in own) else ['--do', ORDINARY]) + words


def pictures(it):
    from before import program
    every, before, folder = it.plan.get('picture', {}), f'v{it.plan["before"]}', it.place / 'pictures'
    names = it.given.names or [*every]
    if wrong := [name for name in names if name not in every or 'file' not in every[name] or not {'shot', 'tour', 'run'} & {*every[name]}] or not names:
        raise Problem(f'plan.toml makes no picture {", ".join(wrong) if names else "at all"}. Each has a file, and a shot, a tour or something to run.')
    if git('status', '--porcelain', '--', 'engine', 'game'):
        raise Problem('engine/ or game/ has changes that are in no commit, and the pictures would show them.')
    if any('seconds' in every[name] for name in names):
        shared.needs('ffmpeg', why='Making films')
    shared.build()
    if any(every[name].get('pair') for name in names):
        git('fetch', '-q', 'origin', f'refs/tags/{before}:refs/tags/{before}')
        program(before)  # now, because nobody should build in a place for games
    for place in (folder, it.place / 'logs'):
        place.mkdir(exist_ok=True)

    def take(name):
        """Plays what the plan says, in the place that this has already. Gives back what is wrong with it."""
        what, scene, log = every[name], f'release-{name}', it.place / f'logs/{name}.txt'
        if 'shot' in what:
            made, words = BUILD / 'scenes' / scene, ['shot', scene, *(['--base', before] if what.get('pair') else []), *as_a_picture(shlex.split(what['shot']))]
        elif 'tour' in what:
            made = BUILD / 'release-walks' / name
            words = ['tour', *shlex.split(what['tour']), '--pictures', '--out', str(made)]
        else:
            made, words = ROOT, ['run', *shlex.split(what['run'])]
        sources = {'after': made / what['file'], **({'before': made.with_name(f'{scene}_before') / what['file']} if what.get('pair') else {})}
        with open(log, 'w') as said:
            code = subprocess.run([sys.executable, '-B', str(ROOT / 'tools/beyond.py'), *words], cwd=ROOT, stdout=said, stderr=subprocess.STDOUT, env=dict(os.environ, HAS_PLACE='1')).returncode
        if code or not all(source.exists() for source in sources.values()):
            return f'{name} did not come out, see {near(log)}'
        wanted = [(source, f'{name}-{when}.webp') for when, source in sources.items() if what.get('pair')]
        if file_of(name, what) in it.shown or not wanted:  # what only waits for its place on the page, too
            wanted.append((sources['after'], file_of(name, what)))
        return '\n'.join(filter(None, ((keep_film if 'seconds' in what else keep)(source, folder / file, what) for source, file in wanted)))

    wrong = dict(zip(names, shared.everywhere(take, names)))
    it.notes(pictures=it.notes().get('pictures', {}) | {name: git('rev-parse', 'HEAD') for name in names if not wrong[name]})
    if any(wrong.values()):
        raise Problem('\n'.join(filter(None, wrong.values())))
    if large := too_large(it):
        it.next = 'pictures again'
    return [f'{len(names)} pictures in {near(folder)}', *large, 'Look at each of them at full size, and whether the words beside it are true.']


def keep(source, target, what):
    """A picture of the game as the page has it, or for the pull request (WebP) in its whole size"""
    from PIL import Image
    image = Image.open(source).convert('RGB')
    if target.suffix == '.webp':
        return image.save(target, quality=88, method=6)
    if (width := what.get('width', 1280)) < image.width:
        image = image.resize((width, round(image.height * width / image.width)), Image.LANCZOS)
    return image.save(target, quality=88, optimize=True, progressive=True)


def keep_film(source, target, what):
    """Some seconds of a film as WebP that moves. It takes every third picture of the game's 60 a second, so each step is as long as the next. Pillow writes it and
    not ffmpeg, which never puts a whole picture in between: where light changes slowly, blocks of older pictures stay then. Gives back what is wrong."""
    from PIL import Image
    with tempfile.TemporaryDirectory() as folder:
        done = subprocess.run(['nice', 'ffmpeg', '-loglevel', 'error', '-ss', str(what.get('from', 0)), '-t', str(what['seconds']), '-i', str(source),
                               '-vf', f'fps=20,scale={what.get("width", 640)}:-2:flags=lanczos', f'{folder}/%04d.png'], capture_output=True, text=True)
        first, *others = [Image.open(picture) for picture in sorted(Path(folder).iterdir())] or [None]
        if done.returncode or not first:
            return f'{target.name}: ffmpeg finds no such part of {near(source)} {" ".join(done.stderr.split())[-200:]}'.strip()
        first.save(target, save_all=True, append_images=others, duration=50, loop=0, quality=what.get('quality', 60), method=4)
    seconds = (len(others) + 1) / 20
    return f'{target.name}: {source.name} ends after {seconds:g} of its {what["seconds"]:g} seconds' if seconds < what['seconds'] - 0.1 else ''


def needed_pictures(it):
    """The files that the page and the pull request show"""
    return [*it.shown, *it.pairs]


def make_release(it, root):
    """Turns the files of a state into those of its release: the section in the changelog, the page with its pictures, and its line in the overview"""
    news = re.sub(r'<[^>]+>', '', re.search(r'^<p align="center">(?!<img)(.*)</p>$', it.page, re.M)[1])
    changelog.release(it.version, root)
    changelog.choose(it.version, f'{news} [Its page](docs/releases/{it.tag}.md) has pictures{" and says what is not in it yet" * it.is_pre}.', it.leads.values(), root)
    (root / f'docs/releases/{it.tag}.md').write_text(it.page, encoding='utf-8')
    images = root / 'docs/images' / it.tag
    images.mkdir(parents=True, exist_ok=True)
    for name in it.shown:
        shutil.copy(it.place / 'pictures' / name, images)
    overview, before = root / 'docs/releases/overview.md', f'- [{it.plan["before"]}](v{it.plan["before"]}.md)'
    overview.write_text(text(overview).replace(before, f'- [{it.version}]({it.tag}.md): {it.plan["overview"]}\n{before}', 1), encoding='utf-8')


def request(it, head, media):
    """The words of the pull request, in the shape of docs/PULL-REQUESTS.md. Its pictures are those of the page, as the commit HEAD has them, and the pairs of
    a commit of pr-media."""
    raw, plan, rows, pairs = release_notes.RAW, it.plan, [], []
    for name, what in plan.get('picture', {}).items():
        if what.get('pair'):
            pairs.append(f'| {what.get("shows", name)} | ' + ' | '.join(f'<img src="{raw}/{media}/prs/{it.branch}/{name}-{when}.webp" width="400">' for when in ('before', 'after')) + ' |')
        elif 'shows' in what:
            wide = what.get('width', 640) if 'seconds' in what else what.get('width', 1280) // 2  # a picture is as sharp as a good display then
            rows.append(f'| {what["shows"]} | <img src="{raw}/{head}/docs/images/{it.tag}/{file_of(name, what)}" width="{wide}"> |')
    tables = [f'| | {plan["before"]} | {it.version} |\n| --- | --- | --- |\n' + '\n'.join(pairs)] * bool(pairs) + ['| | |\n| --- | --- |\n' + '\n'.join(rows)] * bool(rows)
    said = plan['request']
    ran = re.sub(r'(?m)^- (?!\[)', '- [x] ', said['checked'].strip())
    parts = [f'**{it.version}:** {plan["overview"]}', f'[The page for players]({changelog.PLACE}/blob/{head}/docs/releases/{it.tag}.md) has its pictures, and the changelog its '
             'section. Merging publishes nothing. The tag, the files and the page in the browser follow.', said.get('why', '').strip(),
             '## What changed', '\n'.join(f'- **{sentence}**' for sentence in it.leads), '## Proof', *tables, '' if tables else 'The page for players shows it.',
             '## Checked', ran, f'**Adventures and saves:** {said["saves"].strip()}', f'**Open:** {said["open"].strip()}']
    return '\n\n'.join(filter(None, parts)) + '\n'


def cut(it):
    has_main(it)
    need = lacks(it)[0] + [f'there is no {name}, `release pictures` makes it' for name in needed_pictures(it) if not (it.place / 'pictures' / name).exists()]
    if need:
        raise Problem('\n'.join(['Something is missing:', *need]))
    said = [*unseen(it), *looked_through(it)]
    said += [f'{name} shows an older state than this' for name, commit in it.notes().get('pictures', {}).items()
             if name in it.plan.get('picture', {}) and not holds('diff', '--quiet', commit, it.state, '--', *shared.PLAYED)]
    lines = make_branch(it)
    head, media, words = git('rev-parse', 'HEAD', tree=it.tree), keep_pairs(it), it.place / 'request.md'
    words.write_text(request(it, head, media), encoding='utf-8')
    it.notes(state=it.state, head=head)
    if not it.given.publish:
        it.next = 'cut --publish, which opens the pull request'
        return [f'{it.branch} has {len(lines)} commits. Read `git -C {near(it.tree)} show`, the page and {near(words)}', *said, *lines]
    if media:
        git('push', '-q', 'origin', f'{media}:refs/heads/pr-media', tree=it.media)
    git('push', '-q', 'origin', it.branch, tree=it.tree)
    there = json.loads(workflows.github('pr', 'list', '--head', it.branch, '--state', 'open', '--json', 'number') or '[]')
    if there:
        workflows.github('pr', 'edit', there[0]['number'], '--title', it.version, '--body-file', words)
    number = there[0]['number'] if there else workflows.github('pr', 'create', '--base', 'main', '--head', it.branch, '--title', it.version, '--body-file', words).rpartition('/')[2]
    it.next = 'tag, once it is merged'
    return [f'It is pull request {number}. When it is right: gh pr merge {number} --auto --merge --match-head-commit {head}', *lines]


def make_branch(it):
    """Makes the branch of the release in a checkout of its own, from origin/main, or from where it is on GitHub already. In the end it has exactly the files of the
    state and what the release changes in them. Gives back a line for each commit."""
    tree = it.tree
    if not (tree / '.git').exists():
        git('worktree', 'add', '-q', '-f', '--detach', tree, 'origin/main')
    elif git('status', '--porcelain', tree=tree):
        raise Problem(f'{near(tree)} has changes that are in no commit. What should be in the release belongs into the state, the page or the plan.')
    known = git('ls-remote', 'origin', f'refs/heads/{it.branch}').split('\t')[0]
    if known:
        git('fetch', '-q', 'origin', it.branch)
    git('switch', '-q', '--no-track', '-C', it.branch, known or 'origin/main', tree=tree)
    try:
        git('read-tree', '-m', '-u', 'HEAD', it.state, tree=tree)
        make_release(it, tree)
        git('add', '-A', tree=tree)
        whole = git('write-tree', tree=tree)
        tests = subprocess.run([sys.executable, '-B', '-m', 'unittest', *READ], cwd=tree, capture_output=True, text=True) if READ else None
        if tests and tests.returncode:
            raise Problem('The tests that read the release find mistakes:\n' + tests.stderr.strip())
        git('reset', '-q', tree=tree)
        changed, own, lines = differ('HEAD', whole, tree), {*differ(it.state, whole, tree)}, []
        for words, files in [*shares(it, [name for name in changed if name not in own]), (it.version, [name for name in changed if name in own])]:
            if files:
                git('--literal-pathspecs', 'add', '-A', '-f', '--pathspec-from-file=-', '--pathspec-file-nul', tree=tree, input='\0'.join(files))
                git('commit', '-q', '-m', words, tree=tree)
                lines.append(f'{git("log", "-1", "--format=%h %s", tree=tree)[:110]}, {len(files)} files')
        if git('rev-parse', 'HEAD^{tree}', tree=tree) != whole:
            raise Problem('The commits do not hold the state and its release.')
    except BaseException:
        git('reset', '-q', '--hard', tree=tree)
        git('clean', '-q', '-f', '-d', tree=tree)
        raise
    return lines


def keep_pairs(it):
    """Puts the pictures with the version before beside them into a checkout of the branch pr-media. Gives back the commit that has them, if there are any."""
    media, folder = it.media, it.media / 'prs' / it.branch
    if not it.pairs:
        return ''
    git('fetch', '-q', 'origin', 'pr-media')
    known = git('rev-parse', 'FETCH_HEAD')
    if not (media / '.git').exists():
        git('worktree', 'add', '-q', '-f', '--detach', media, known)
    elif not holds('merge-base', '--is-ancestor', known, 'HEAD', tree=media):
        git('merge', '-q', '--ff-only', known, tree=media)
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    for name in it.pairs:
        shutil.copy(it.place / 'pictures' / name, folder)
    git('add', '-A', f'prs/{it.branch}', tree=media)
    if not holds('diff', '--cached', '--quiet', tree=media):
        git('commit', '-q', '-m', f'Pictures for {it.branch}', tree=media)
    return git('rev-parse', 'HEAD', tree=media)


def merged(it):
    """The commit with which the release has come into main"""
    git('fetch', '-q', 'origin', 'main')
    commit = git('log', '-1', '--first-parent', '--diff-filter=A', '--format=%H', 'origin/main', '--', f'docs/releases/{it.tag}.md')
    if not commit:
        raise Problem(f'main has no docs/releases/{it.tag}.md: the pull request of {it.branch} is not merged.')
    return commit


NOT_PLAYED = '{}. Nobody knows from this run how the app plays on an iPhone or an iPad. Look at its pictures, or play it there yourself, before anybody gets the files.'


def tag(it):
    if git('ls-remote', 'origin', f'refs/tags/{it.tag}'):
        return [f'{it.tag} is on GitHub already']
    commit = it.state if it.given.state else merged(it)
    if not holds('merge-base', '--is-ancestor', commit, 'origin/main'):
        raise Problem(f'{commit[:9]} is not in main.')
    name, title, run = git('log', '-1', '--format=%h %s', commit), as_published(it, commit)[0], workflows.run_of('ci.yml', '--commit', commit)
    if not it.given.publish:
        it.next = 'tag --publish'
        return [f'would tag {name} as "{title}", as soon as its checks are right: {run["url"] if run else "GitHub has none"}']
    late = workflows.ended(run, enough=workflows.only_optional_jobs)
    git('fetch', '-q', 'origin', 'main')
    if git('rev-parse', 'origin/main') != commit:
        raise Problem('main has moved since the release merge. Check the freeze before tagging.')
    head = it.notes().get('head')
    if head:
        if not holds('merge-base', '--is-ancestor', head, commit) or not holds('diff', '--quiet', head, commit):
            raise Problem('The merge differs from the checked release branch.')
    if holds('rev-parse', '--verify', f'refs/tags/{it.tag}'):
        if git('rev-parse', f'refs/tags/{it.tag}^{{commit}}') != commit:
            raise Problem(f'The local tag {it.tag} points elsewhere.')
    else:
        git('tag', '-a', it.tag, commit, '-m', title)
    git('push', '-q', 'origin', f'refs/tags/{it.tag}')
    # Only the two superseded runs of this release can give their machines to the tag.
    if head and head != commit:
        for branch, sha, event in (('main', commit, 'push'), (it.branch, head, 'pull_request')):
            duplicate = workflows.run_of('ci.yml', '--branch', branch, '--commit', sha, '--event', event, tries=1)
            if duplicate:
                status = workflows.github('run', 'view', duplicate['databaseId'], '--json', 'status', '--jq', '.status')
                if status in ('in_progress', 'queued', 'pending'):
                    workflows.github('run', 'cancel', duplicate['databaseId'])
    return [f'{it.tag} is {name}', *(f'{job}, because GitHub has no Mac so far. The run of the tag makes this package again.' for job in late if job in ('mac: not begun', 'iphone: not begun')),
            *(NOT_PLAYED.format(job) for job in late if job.startswith('simulator'))]


SUMS = 'SHA256SUMS.txt'
MAC = {trials.MAC_DMG, trials.MAC_ZIP}
IPA = trials.NAME + '-iOS.ipa'
MAC_NOTE = '**The disk image and ZIP for macOS will follow.**'
IOS_NOTE = '**The iPhone and iPad app will follow.**'
REQUIRED = MAC | {xbox.ASSET} | {trials.NAME + '-' + end for end in ('Android.apk', 'Linux.AppImage', 'PortMaster.zip', 'Switch.nro', 'Windows-Setup.exe', 'Windows.zip', 'iOS.ipa')}


def tag_run(it):
    git('fetch', '-q', 'origin', f'refs/tags/{it.tag}:refs/tags/{it.tag}')
    run = workflows.run_of('ci.yml', '--branch', it.tag, '--event', 'push', '--commit', git('rev-parse', f'{it.tag}^{{commit}}'))
    if not run:
        raise Problem(f'GitHub has no push run for {it.tag}.')
    return run


def ready_to_assemble(jobs):
    """Only optional and assembly jobs may still be pending."""
    return (any(job['name'] == 'CI gate' and job['conclusion'] == 'success' for job in jobs)
            and all(job['conclusion'] == 'success' or workflows.optional_job(job['name']) or job['name'].startswith('release')
                    for job in jobs))


def files(it):
    run, name = tag_run(it), f'release-{it.tag}'
    number = run['databaseId']

    def made():
        answer = workflows.github('api', f'repos/{{owner}}/{{repo}}/actions/runs/{number}/artifacts?name={name}')
        return any(not item['expired'] for item in json.loads(answer)['artifacts'])

    def enough(jobs):
        core = [job for job in jobs if not workflows.optional_job(job['name'])]
        if any(job['conclusion'] in ('failure', 'timed_out', 'cancelled') for job in core):
            return True
        assembling = any(job['name'].startswith('release') and not job['conclusion'] for job in core)
        return made() or (not assembling and ready_to_assemble(jobs))

    late = workflows.ended(run, needed=False, enough=enough)
    idle = [job for job in late if workflows.optional_job(job.split(':')[0])]
    wrong = [job for job in late if job not in idle]
    if wrong:
        raise Problem('\n'.join(['The tag needs another look before publication.', *wrong]))
    if not made():
        if not it.given.publish:
            raise Problem(f'No files yet. To assemble the packages separately: release files {it.version} --publish')
        jobs = json.loads(workflows.github('run', 'view', number, '--json', 'jobs'))['jobs']
        if not ready_to_assemble(jobs):
            raise Problem(f'The packages and starts of {run["url"]} are not ready.')
        answer = workflows.github('workflow', 'run', 'files.yml', '--ref', 'main', '-f', f'run={number}')
        match = re.search(r'https://\S+/actions/runs/(\d+)', answer)
        if not match:
            raise Problem(f'Cannot identify the files.yml run for {number}. Check the workflow on GitHub.')
        number = int(match[1])
        workflows.ended({'databaseId': number, 'url': match[0]})
    workflows.fetched(it.files, 'run', 'download', number, '--name', name)
    has_mac = check_packages(it.files)
    there = list(it.files.iterdir())
    return [f'{len(there)} files, {sum(file.stat().st_size for file in there) >> 20} MB, in {near(it.files)}',
            *([f'Apple downloads follow automatically. For older tags: release mac {it.version}'] if not has_mac else []),
            *(NOT_PLAYED.format(job) for job in idle if job.startswith('simulator'))]


def check_packages(folder):
    """The Mac can finish later. As soon as either file is there, require both and their checksums."""
    files = list(folder.iterdir())
    has_mac = any(path.name in MAC for path in files)
    required = REQUIRED - {IPA}
    if not has_mac:
        required -= MAC
    missing = (required | {SUMS}) - {path.name for path in files if path.is_file() and path.stat().st_size}
    if missing:
        raise Problem('Missing files: ' + ', '.join(sorted(missing)))
    if wrong := trials.sums(folder):
        raise Problem(f'These are not the files of GitHub: {", ".join(wrong)}')
    return has_mac


def has_files(it):
    if not it.files.is_dir():
        raise Problem(f'There is no {near(it.files)}. `release files {it.version}` fetches them.')


def try_files(it):
    has_files(it)
    check_packages(it.files)
    names, out = it.given.names or trials.NAMES, it.place / 'tried'
    if unknown := [name for name in names if name not in trials.NAMES]:
        raise Problem(f'There is no {", ".join(unknown)} to try, only {", ".join(trials.NAMES)}.')
    fingerprint, tried = shared.digest(it.files / SUMS), previous_trials(it)
    results = trials.use(it, names, out)
    if shared.digest(it.files / SUMS) != fingerprint:
        raise Problem('The packages changed during the trials. Repeat them.')
    it.notes(tried=tried | results, sums=fingerprint)
    lines = [f'{name}: {result}' for name, result in results.items()]
    if any(result.startswith('WRONG') for result in results.values()):
        raise Problem('\n'.join(lines))
    return [*lines, f'Look at the pictures in {near(out)}.']


def previous_trials(it):
    notes = it.notes()
    return notes.get('tried', {}) if notes.get('sums') == shared.digest(it.files / SUMS) else {}


def website():
    older = workflows.run_of('pages.yml', '--branch', 'main', tries=1)
    workflows.github('workflow', 'run', 'pages.yml', '--ref', 'main')
    workflows.ended(workflows.run_of('pages.yml', '--branch', 'main', older=older))


def publish(it):
    has_files(it)
    has_mac = check_packages(it.files)
    tried = previous_trials(it)
    lines = [f'{name}: {tried.get(name, "nobody has tried it")}' for name in trials.NAMES if not tried.get(name, '').startswith('right')]
    if it.given.publish and any(name not in tried or tried[name].startswith('WRONG') for name in trials.NAMES):
        raise Problem('\n'.join(['Run the missing or failed trials before publishing.', *lines]))
    git('fetch', '-q', 'origin', 'main')
    title, words = as_published(it, 'origin/main')
    notes, out = it.place / 'words.md', it.place / 'published'
    for note in ([MAC_NOTE] if not has_mac else []) + ([IOS_NOTE] if not (it.files / IPA).exists() else []):
        words = words.replace('</h2>', '</h2>\n\n' + note, 1)
    it.next = 'back'
    notes.write_text(words, encoding='utf-8')
    every = sorted(it.files.iterdir())
    about = ['--title', title, '--notes-file', notes, *(['--prerelease', '--latest=false'] if it.is_pre else ['--latest'])]
    if not it.given.publish:
        it.next = 'publish --publish'
        return [f'would publish {len(every)} files as "{title}" with the words of {near(notes)}, then update {trials.SITE}', *lines]
    try:
        there = {one['name']: one['digest'] for one in json.loads(workflows.github('release', 'view', it.tag, '--json', 'assets'))['assets']
                 if one['state'] == 'uploaded'}
    except Problem:
        workflows.github('release', 'create', it.tag, *every, '--verify-tag', *about)
    else:  # its files never change, but the last time may have ended among them
        if (set(there) & (MAC | {IPA})) - {file.name for file in every}:
            raise Problem('Apple files have already been added. Check the published downloads before resuming.')
        for file in every:
            if file.name in there and there[file.name] != 'sha256:' + shared.digest(file):
                raise Problem(f'{file.name} differs from the public release.')
        if missing := [file for file in every if file.name not in there]:
            workflows.github('release', 'upload', it.tag, *missing, '--clobber')
        workflows.github('release', 'edit', it.tag, '--draft=false', *about)
    lines.append(f'{changelog.PLACE}/releases/tag/{it.tag} is there')
    website()
    trial = trials.Trials(it, out)
    results = [f'{trials.SITE} as a visitor finds it: {trial.one("visit")}', f'{it.plan["before"]} finds {it.version} and becomes it: {trial.one("find")}']
    if any('WRONG' in result for result in results):
        raise Problem('\n'.join([*lines, *results]))
    return [*lines, *results, 'Look at the release and at the website yourself, and start the file for this PC once.']


def mac(it):
    """Complete an existing release. Only the list of checksums can replace an uploaded file."""
    has_files(it)
    if check_packages(it.files):
        return ['The Mac disk image and ZIP were already included.']
    if not (it.files / IPA).is_file():
        return [f'Apple downloads follow automatically. To resume: gh workflow run apple.yml --ref main -f tag={it.tag}']
    run = tag_run(it)
    jobs = json.loads(workflows.github('run', 'view', run['databaseId'], '--json', 'jobs'))['jobs']
    if not any(job['name'] == 'mac' and job['conclusion'] == 'success' for job in jobs):
        raise Problem(f'Wait for the Mac job to pass in {run["url"]}, then repeat this step.')
    folder = workflows.fetched(it.place / 'mac', 'run', 'download', run['databaseId'], '--name', 'macos')
    packages = sorted(folder.iterdir())
    if {f.name for f in packages} != MAC or any(not f.is_file() or not f.stat().st_size for f in packages):
        raise Problem('The Mac artifact is incomplete or contains unexpected files.')
    trials.check_mac_zip(folder / trials.MAC_ZIP, it.version)
    sums = folder / SUMS
    lines = text(it.files / SUMS).splitlines() + [f'{shared.digest(f)}  {f.name}' for f in packages]
    sums.write_text(''.join(f'{line}\n' for line in sorted(lines, key=lambda line: line[66:].casefold())), encoding='utf-8')
    data = json.loads(workflows.github('release', 'view', it.tag, '--json', 'assets,isDraft'))
    there = {item['name']: item['digest'] for item in data['assets'] if item['state'] == 'uploaded'}
    if data['isDraft'] or not there:
        raise Problem(f'Publish {it.tag} first.')
    if set(there) - {f.name for f in it.files.iterdir()} - {f.name for f in packages}:
        raise Problem('The public release has other files. Check its list before replacing any checksums.')
    for file in [*it.files.iterdir(), *packages]:
        if file in packages and file.name not in there:
            continue
        if file.name == SUMS and there.get(SUMS) in (None, 'sha256:' + shared.digest(sums)):
            continue  # interrupted after the upload, or while replacing the list
        if there.get(file.name) != 'sha256:' + shared.digest(file):
            raise Problem(f'{file.name} differs from the public release.')
    git('fetch', '-q', 'origin', 'main')
    notes = it.place / 'mac-words.md'
    notes.write_text(as_published(it, 'origin/main')[1], encoding='utf-8')
    if not it.given.publish:
        it.next = 'mac --publish'
        return [f'would complete {it.tag} with {", ".join(f.name for f in packages)}, {SUMS}, the notes and the website']
    if missing := [file for file in packages if file.name not in there]:
        workflows.github('release', 'upload', it.tag, *missing)
    if there.get(SUMS) != 'sha256:' + shared.digest(sums):
        workflows.github('release', 'upload', it.tag, sums, '--clobber')
    workflows.github('release', 'edit', it.tag, '--notes-file', notes)
    website()
    result = trials.Trials(it, it.place / 'published').one('visit')
    if result.startswith('WRONG'):
        raise Problem(result)
    return [f'{it.tag} now includes the Mac disk image and ZIP. Website: {result}']


def back(it):
    commit, state = merged(it), it.state if it.given.state else it.notes().get('state')
    if not state or not holds('merge-base', '--is-ancestor', state, 'HEAD'):
        raise Problem(f'This has to run where the branch is checked out that {it.version} was cut from. ' + (f'It has {state[:9]}.' if state else '--state names the commit.'))
    if holds('merge-base', '--is-ancestor', commit, 'HEAD'):
        lines = [f'{it.version} is in this branch already']
    elif git('status', '--porcelain', '--untracked-files=no'):
        raise Problem('Something here is in no commit yet.')
    else:
        # main has this state and what the release has changed in it. With this commit git knows that, and looks only at what is new on both sides
        both = git('commit-tree', 'origin/main^{tree}', '-p', state, '-p', 'origin/main', '-m', f"Merge branch 'main': {it.version}")
        if not holds('merge', '-q', '--no-ff', '-m', f'Merge the state of {it.version}', both):
            raise Problem(f'git could not merge all of it. An entry in changelog.d that has changed since then keeps only what is new now:\n{git("status", "--short")}')
        lines = [f'{git("log", "-1", "--format=%h %s")}, {len(differ("HEAD^1", "HEAD"))} files']
    if (it.tree / '.git').exists() and not git('status', '--porcelain', tree=it.tree):
        git('worktree', 'remove', it.tree)
        git('branch', '-D', it.branch)
        lines.append('the checkout of the release and its branch on this PC are gone')
    if (it.place / 'plan.toml').exists():
        for name in ('files', 'tried', 'published'):  # nobody needs those of the version before any more, and GitHub has them
            shutil.rmtree(it.all / it.plan['before'] / name, ignore_errors=True)
    it.next = 'plan, for the next version'
    return lines + keep_adventures(it)


def keep_adventures(it):
    """Lets the program of this version write adventures of its own, with which every later one has to go on"""
    from before import program
    folder = f'engine/tests/players/{it.version}'
    if (ROOT / folder).is_dir():
        return []
    git('fetch', '-q', 'origin', f'refs/tags/{it.tag}:refs/tags/{it.tag}')
    tree = program(it.tag)
    done = shared.heavy([sys.executable, '-B', tree / 'engine/tools/leave_saves.py', it.version, '--build', tree / 'build', '--out', ROOT / folder], capture=True)
    if done.returncode:
        shutil.rmtree(ROOT / folder, ignore_errors=True)
        it.next = 'back again'
        return [f'its adventures for the tests of later versions could not be written: {" ".join(done.stdout.split())[-300:]}']
    git('add', folder)
    git('commit', '-q', '-m', f'The adventures of {it.version} for later versions', '--', folder)
    return [f'{folder} has adventures of this version, with which every later one has to go on (`tour`)']


STEPS = {'ahead': ahead, 'plan': plan, 'check': check, 'pictures': pictures, 'cut': cut, 'tag': tag, 'files': files, 'try': try_files, 'publish': publish, 'mac': mac, 'back': back}


def short(it, step, lines, most=8):
    """These lines, or the first of them. A file has all."""
    whole = it.place / f'logs/{step}.txt'
    if it.place.is_dir():
        whole.parent.mkdir(exist_ok=True)
        whole.write_text('\n'.join(lines) + '\n', encoding='utf-8')
    return lines if len(lines) <= most else [*lines[:most], f'… and {len(lines) - most} more lines in {near(whole)}']


def main(given):
    steps, order = given.step.split(','), [*STEPS, '']
    if unknown := [step for step in steps if step not in STEPS]:
        raise Problem(f'There is no step {", ".join(unknown)}. They are {", ".join(STEPS)}.')
    for step in steps:
        it = Release(given)
        try:
            lines = STEPS[step](it)
        except (Problem, SystemExit) as problem:
            raise Problem('\n'.join(short(it, step, str(problem).splitlines()))) from None
        print(*short(it, step, lines), f'next: {it.next or order[order.index(step) + 1]}', sep='\n', flush=True)
    return 0
