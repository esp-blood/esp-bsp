# Agent guide

This checkout owns reusable board support and physical image profiles.
Begin with `git status --short --branch` and preserve unrelated edits.

## Scope and validation

Follow the [board checks](docs/watcher.md#board-checks) and
[qualification criteria](docs/qualification.md). Cite hardware facts at their use.
Preserve unknown revisions. Run `python3 tools/ci/check.py` and the relevant
[native checks](docs/ci.md) with and without optional initialization data.
Keep applications in demos and general peripheral interfaces in esp-hal.
Verify the exact revision in `sdk.rev` before updating dependent applications.

## Work in small verified steps

Follow the [pstack feature playbook](https://github.com/cursor/plugins/blob/af458a9b16b38f5777f6961c27cd628910380dfa/pstack/skills/poteto-mode/playbooks/feature.md)
within the owner's authorization.

1. Write the acceptance check first. Identify prerequisites, independent tasks,
   shared writes, and the smallest change each reviewer can verify.
2. Separate compiler, SDK, board, application, and test changes. Assign a
   single owner to shared build configuration and dependency locks.
3. Run the smallest relevant checks. Review the actual product of each stage.
   Record design decisions and their evidence in `docs/decisions.tsv`.
4. Review staged changes. Use the [commit rules](CONTRIBUTING.md). Use English
   for all commit messages, source, and engineering documents. Keep the two
   README files in sync. Only commit authorized work.
5. Stop at local review while private. Never push, post an issue, open a public
   PR, change visibility, or publish without explicit authorization.

Keep private logs, toolchains, binaries and device identifiers out of Git.
Separate host, build, emulation and physical observations. Device operations
need explicit current authorization and a confirmed target and interface.
Never erase by default. Follow the [private terms](LICENSE.md).
