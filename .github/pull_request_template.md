## What and why

<!-- What this changes and the reason. Link the issue if there is one. -->

## Checklist

- [ ] `make validate` passes (`make check` before pushing, if you can run Docker)
- [ ] Tests added or changed for the new behaviour
- [ ] CHANGELOG.md updated under the next version
- [ ] Terminal behaviour changes update [docs/terminal.md](../docs/terminal.md) and cite the rule ID (TIO-xx)
- [ ] No dynamic memory, no libc calls in `src/`, C89 in the C files, and nothing that breaks multiple instances
