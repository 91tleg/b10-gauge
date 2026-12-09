---
name: commit
description: Branch, commit and pull request rules for this repository. Use before creating a branch, committing, or opening a pull request.
---

# Commits and Pull Requests

## Branches

Create a new branch from `main` for each feature. Use
`<type>/<short-kebab-case-description>`, such as `feat/rotary-knob`,
`fix/uart-overflow`, or `chore/update-toolchain`.

## Messages

Create a git commit in conventional-commit format: `type(scope): description`.
- type: `feat`, `fix`, `refactor`, `perf`, `docs`, `style`, `test`, `build`,
  `ci`, `chore`, `revert`. Append `!` before `:` for breaking changes.
- scope: the module, driver or area affected. Omit it when no single area
  fits.
- description: imperative, concise, at least 5 characters.
- Keep the subject within 50 characters and body lines within 72.

## Steps

- Run clang-format on the C sources and headers that changed.
- Use bullets in the body when details are needed.
- Describe the changes made and their effect.
- Do not copy the request into the message.
- Never add a co-author.
- Do not refer to uncommitted files or internal instructions.
