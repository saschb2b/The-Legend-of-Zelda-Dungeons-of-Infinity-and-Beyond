---
name: pr-description
description: Write, check or shorten the title and the text of a pull request, for this repository or from a fork of it. Use it before you open a pull request, whenever its text changes, and after new commits that change what it says.
---

# The text of a pull request

[docs/PULL-REQUESTS.md](../../../docs/PULL-REQUESTS.md) has the shape, an example that you can copy, and how the pictures are made. This is the order in which it goes quickly.

1. **What does a player notice?** One sentence. If there is none, say what is safer or faster now, and for whom. That sentence is the title.
2. **Proof first, words afterwards.** Whatever one sees needs pictures of the same moment before and after: `shot … --before`, or `film … --before` for what moves. Open them at full size and look at them yourself before you show them to somebody. Speed needs numbers from both states on the same PC. The rest needs three to five lines of a test that failed before.
3. **Write the draft** into `build/request.md`, with the headings of the template. Only what really ran is ticked under **Checked**. What could not run, a real handheld above all, stands under **Open**.
4. **Leave out** paths, names of functions, the story of how you found it and every sentence that praises the work. Whoever wants to know how it works follows a link to the document or reads the commits.
5. **Ask about rules, balance and controls** under `## Decision for the owner`: one question, what you propose, what the other way would be. Leave auto-merge off until the owner decides.
6. **The two last lines are promises:** whose work it is, and under which terms it may be published. Leave their words as they are, and tick them only if they are true for everything in the request. In a fork the person you work for has read both.
7. **Let the script read it.** It knows from git what has changed, and says what is missing with lines to copy:

   ```sh
   python3 .claude/skills/pr-description/scripts/check_pr_description.py build/request.md --title "What a player notices"
   ```

   It cannot see whether the pictures show what the words say. That is for you.
8. **Open it as a draft** when pictures have to go to `pr-media` first or something is not finished. When you add commits later, read the text again: it says what the whole request does, not what the first commit did.

The request of somebody else is for the skill `review-pr`.
