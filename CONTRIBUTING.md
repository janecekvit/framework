# Contributing

1. **Open an issue** that says what is wrong or missing. A vulnerability is never an issue: report it as [SECURITY.md](SECURITY.md) describes.
2. **Work on a branch** cut from `master`. The rules for code, naming, comments, tests and examples are in [AGENTS.md](AGENTS.md); they hold for people as well as for coding agents. A bug fix comes with a test that fails on the old code.
3. **Run the three presets** `cpp23-debug`, `cpp23-release` and `cpp20-debug`, as the section *Build and test* of [AGENTS.md](AGENTS.md) shows.
4. **Open a pull request** that closes the issue. List every change of the public API: the projects that use the library are not visible here. CI has to be green on all compilers.

## Abandoned issues and pull requests

Work made with an AI agent is welcome under the same rules as any other: its author understands it and answers questions about it. An issue or a pull request that waits for its author carries the label `needs answer`, and a comment or a push removes it. After 14 days without either, it is closed with the label `abandoned`, even when it is valid. The maintainer opens it again once the author answers. The maintainer may still fix a valid defect from an abandoned issue.

## Merging

The maintainer merges, squashed, and makes the releases.

Contributions are licensed under the [MIT license](LICENSE) of the project.
