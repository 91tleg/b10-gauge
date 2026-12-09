# Repository Guidelines

## Code

- Follow applicable MISRA C guidance.
- Wrap integer macro values with spaced parentheses, for example
  `#define RETRY_MS ( 500u )`.
- Include headers by their full path.
- Comment where it explains a decision, invariant, or non-obvious behavior.
- Use plain punctuation and avoid em dashes.
- Use American English only.

## Workflow

- Before changing code, and before reporting a change complete, follow the
  `review` skill.
- Run tests or a firmware build when a change is significant or a specific
  concern needs checking, not after every small edit. The `verify` skill has
  the commands.
- Honor the user's verification scope, including requests not to build the
  device. Report exactly what ran and what remains unverified.
- Before creating a branch, commit, or pull request, follow the `commit`
  skill. Do not add yourself as a co-author.

Skills are in `.agents/skills/`. Each has a link in `.claude/skills/`.
