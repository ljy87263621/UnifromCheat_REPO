# Trainer Workspace Management

`D:\Documents\Trainer` is the management repository for the local Trainer
project tree. It owns project layout, repository ownership notes, ignore
rules, archive handling, and recovery checkpoints.

It does not own game hooks, injectors, native runtimes, trainer GUI behavior,
BepInEx plugins, CE tables, or license signing. Those tasks belong to the
corresponding project repository.

## Managed Projects

| Project | Entry path | Ownership |
|---|---|---|
| Trainer management | `D:\Documents\Trainer` | Directory management and workspace recovery |
| DNO DLL branch | `Diplomacy Is Not An Option\Trainer UI\DLL注入版` | DNO Injector, Native DLL Runtime, IPC, hooks, tests, and releases |
| DNO Standalone branch | `Diplomacy Is Not An Option\Trainer UI\Standalone版` | External GUI compatibility and rollback line |
| Unified AppUI | `通用项目\Trainer UI\Unified AppUI` | Trainer package launcher and deployment |
| Unified Keygen | `通用项目\Trainer UI\Unified Keygen` | Independent signing and product registry |
| Unified Trainer Framework | `通用项目\Trainer UI\Unified Trainer Framework` | Future shared GUI and runtime contracts |

The detailed ownership and recovery record is maintained in
`WORKSPACE_MAINTENANCE_HANDOFF.md`.

## Maintenance Rules

1. Confirm the applicable project entry and Git root before changing files.
2. Preserve user changes; do not use `reset`, `checkout`, `clean`, destructive
   overwrites, or broad moves without explicit approval.
3. Keep generated caches, temporary builds, and probe outputs out of long-term
   source history. Remove only items confirmed to be regenerable and ignored.
4. Keep game SDK materials under the owning game's `Trainer UI/SDK/` directory.
5. Dispatch feature, debugging, testing, and release work to the owning
   project instead of implementing it here.

## Recovery Entry Points

- Workspace ownership: `WORKSPACE_MAINTENANCE_HANDOFF.md`
- Global rules: `AGENTS.md`
- DNO repository: `Diplomacy Is Not An Option\AGENTS.md`
- DNO DLL branch: `Diplomacy Is Not An Option\Trainer UI\DLL注入版`
- DNO Standalone branch: `Diplomacy Is Not An Option\Trainer UI\Standalone版`
