# Issue labels

Daytona is written almost entirely by Claude, working from GitHub issues. The labels tell a
Claude thread which issue to pick up next and which ones to leave for Casey. Every open issue
should have one priority, one type and at least one area.

## Gates: Claude skips these

| Label | Meaning |
|---|---|
| `human needed` | The next step is Casey's: a design or product decision, an account (freedesktop.org, a domain, a package archive), hardware, or anything public in the project's name. Say in the issue what is needed. |
| `blocked` | Waits on another issue. The body names it, for example "Depends on: #58". Remove the label when that issue closes. |
| `too big` | Needs a significant rewrite. Casey decides whether it is ever worth doing. |

## Priority

| Label | Meaning |
|---|---|
| `priority: high` | Take before any other ready issue: robustness, data loss, or work other issues depend on. |
| `priority: normal` | The default. |
| `priority: low` | Nice to have. |

## Type

| Label | Meaning |
|---|---|
| `bug` | Something doesn't work as intended. |
| `feature` | New behaviour, or an NT feature Daytona lacks. |
| `polish` | Visual detail or NT fidelity on something that already works. |
| `chore` | CI, packaging, docs, refactors and repository upkeep. |

## Area

`shell` (taskbar, Start menu, desktop, notification area, session start-up and the theme tool),
`labwc patch` (Daytona's labwc patches and compositor configuration), `control panel` (applets
and Properties dialogs), `greeter/lock` (login greeter, lock screen, screen saver) and
`packaging` (Debian packages, the apt repository and release workflows). An issue can have
more than one.

## Provenance

`from public` marks an issue filed by someone outside the project (the issue forms add it).
Before starting one, check it against [AGENT.md](../AGENT.md)'s design scope and scope
boundaries. If it is out of scope or needs a design call, label it `human needed` and say why
instead of building it.

`dependencies` and `github_actions` are applied by Dependabot. `duplicate` and `wontfix` are
for closing issues.

## Choosing the next issue

1. Leave out every issue labelled `human needed`, `blocked` or `too big`, and any issue another
   thread is already working on (an open pull request or branch that references it).
2. Take the highest priority: `priority: high`, then `normal`, then `low`. An issue with no
   priority counts as `normal`.
3. Within one priority, take the lowest issue number.

## Labelling new issues

When Claude files an issue, it adds a priority, a type and an area, plus `blocked` if the body
names an open dependency. Use `human needed` only when the decision really is Casey's, not
for choices AGENT.md already settles or that a pull request can propose. When an issue turns
out to need Casey part-way through, add `human needed` and comment with the question.
