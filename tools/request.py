"""One branch and its pull request. Never make a draft ready in the same step as a push."""
import json
import re
import subprocess
import sys

from shared import BUILD, ROOT, Problem

CHECKER = ROOT / '.claude/skills/pr-description/scripts/check_pr_description.py'
PRIVATE = re.compile(r'/(?:home|Users)/[^/\s]+/|[A-Za-z]:\\Users\\|[\w.+-]+@[\w.-]+\.[A-Za-z]{2,}|BEGIN [A-Z ]*PRIVATE KEY', re.I)


def call(*args):
    done = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
    if done.returncode:
        raise Problem((done.stderr or done.stdout).strip() or f'{args[0]} failed')
    return done.stdout.strip()


def look(title, body):
    """Report where something private may be without printing it."""
    added = call('git', 'diff', '--no-ext-diff', '-U0', 'origin/main...HEAD')
    messages = call('git', 'log', '--format=%B', 'origin/main..HEAD')
    for what, text in [('request', title + '\n' + body), ('commits', messages), ('changes', added)]:
        for index, line in enumerate(text.splitlines(), 1):
            if (what != 'changes' or line.startswith('+')) and PRIVATE.search(line):
                raise Problem(f'Check {what}, line {index}, for private details before sending.')
    print('No obvious private details. Read the diff and the description yourself too.')


def main(action):
    title_file, text = BUILD / 'request-title.txt', BUILD / 'request.md'
    title = title_file.read_text().strip() if title_file.exists() else call('git', 'log', '-1', '--format=%s')
    look(title, text.read_text() if text.exists() else '')
    if action == 'look':
        return 0
    branch = call('git', 'branch', '--show-current')
    if not re.fullmatch(r'[a-z0-9-]+/[a-z0-9-]+', branch) or call('git', 'status', '--porcelain'):
        raise Problem('First commit your work on a clean AREA/topic branch.')
    if not text.is_file():
        raise Problem('Write build/request.md first. Start with .github/PULL_REQUEST_TEMPLATE.md.')
    head = call('git', 'rev-parse', 'HEAD')
    found = json.loads(call('gh', 'pr', 'list', '--head', branch, '--base', 'main', '--json',
                            'number,title,headRefOid,isDraft,isCrossRepository,labels,url'))
    if len(found) > 1 or found and found[0]['isCrossRepository']:
        raise Problem('Use the manual steps for forks in CONTRIBUTING.md.')
    if action == 'push':
        call('git', 'push', '-u', 'origin', f'HEAD:refs/heads/{branch}')
        args = ['edit', str(found[0]['number'])] if found else ['create', '--draft', '--base', 'main', '--head', branch, '--title', title]
        print(call('gh', 'pr', *args, '--body-file', text))
        return 0
    if not found or found[0]['headRefOid'] != head:
        raise Problem('Push the branch and its description first.')
    request = found[0]
    if any(label['name'] in ('owner', 'stuck') for label in request['labels']):
        raise Problem('Resolve the open question or blocker first.')
    number = str(request['number'])
    if call('gh', 'pr', 'view', number, '--json', 'body', '--jq', '.body') != text.read_text().strip():
        raise Problem('The description differs. Check it before making the request ready.')
    print(call(sys.executable, '-B', CHECKER, text, '--title', request['title']))
    if request['isDraft']:
        call('gh', 'pr', 'ready', number)
    call('gh', 'pr', 'merge', number, '--auto', '--merge', '--match-head-commit', head)
    print(request['url'])
    return 0
