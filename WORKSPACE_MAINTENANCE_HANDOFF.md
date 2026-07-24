# Trainer Workspace Maintenance Handoff

Updated: 2026-07-24

## Scope

`D:\Documents\Trainer` is the workspace-management repository. It owns
directory layout, project ownership records, ignore rules, archive handling,
and recovery checkpoints. It does not own game hooks, injectors, runtimes,
trainer GUI behavior, BepInEx plugins, or license signing.

## Active Project Roots

| Project | Actual path | Git root | Current baseline |
| --- | --- | --- | --- |
| Trainer management | `D:\Documents\Trainer` | same path | `Unified_AppUI`, `eef1a27` plus current management-doc checkpoint |
| DNO | `D:\Documents\Trainer\Diplomacy Is Not An Option` | same path | `main`, `da4c7aa` |
| DNO DLL injection | `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版` | parent DNO repository | `main`, `da4c7aa` |
| Unified AppUI | `D:\Documents\Trainer\通用项目\Trainer UI\Unified AppUI` | `D:\Documents\Trainer` | managed by root workspace |
| Unified Keygen | `D:\Documents\Trainer\通用项目\Trainer UI\Unified Keygen` | same path | `main`, `0e8239d` |
| Unified Trainer Framework | `D:\Documents\Trainer\通用项目\Trainer UI\Unified Trainer Framework` | same path | `main`, `e3efa46` |

The root management repository and DNO are clean after their documentation
checkpoints, and their tracked branches are synchronized with their configured
remotes as of this handoff. Framework is a local repository with no configured
remote.

## Codex Project Initialization

- `Trainer_目录管理` is the management project for `D:\Documents\Trainer`.
  It owns workspace layout, project registration notes, ignore rules, archive
  handling, and recovery checkpoints only.
- The usable DNO development entry is the registered
  `DNO StandAlone版分支` project at
  `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\Standalone版`;
  its Git root is the parent DNO repository. The parent `Diplomacy Is Not An
  Option` Codex listing still needs a path/entry review before it is treated
  as a separate task entry.
- DNO project-level instructions are initialized in the DNO repository itself,
  so they override the root repository's management-only scope.
- The `DNO DLL分支` entry is initialized at
  `D:\Documents\Trainer\Diplomacy Is Not An Option\Trainer UI\DLL注入版`.
  Its branch-level `AGENTS.md` and `README.md` define the DLL Injector, Native
  Runtime, Hook/recovery, IPC, managed bridge, tests, and release ownership.
- Unified AppUI remains a root-managed product directory, while Unified
  Keygen and Unified Trainer Framework remain independent project roots.

## Ownership and Communication

- DNO owns the DLL injector, Native Runtime, hooks, game SDK, IPC, and
  concrete trainer behavior.
- DNO Standalone is the external GUI compatibility and migration line. The
  Python/Qt and DLL-IPC path remains the rollback baseline until a future
  production GUI is accepted.
- Unified AppUI owns package import, manifest validation, package selection,
  process checks, deployment, and launching package-provided executables.
  It does not implement DNO runtime behavior.
- DNO is delivered to AppUI as a versioned package. AppUI starts the packaged
  DNO injector executable; this is packaging/launch integration, not a
  separate runtime communication channel.
- Unified Keygen is the signing and product-registry authority. Its trust
  chain is `Owner -> Author/Management -> Seller -> Customer`. DNO keeps only
  consumer-side verification.
- Unified Trainer Framework currently contains design documents and schemas,
  but no usable implementation. Treat it as a future migration target, not a
  current DNO dependency.

## Protected Development Worktrees

The following old worktrees contain uncommitted source or build changes and
must not be reset, cleaned, deleted, or overwritten without an explicit
project-owner decision:

- `D:\Documents\Trainer-worktrees\Common-Injected-GUI`
- `D:\Documents\Trainer-worktrees\DNO-DLL`
- `D:\Documents\Trainer-worktrees\DNO-Standalone`
- `D:\Documents\Trainer-worktrees\REPO-BepInEx`

They are historical development scenes, not the current default project
entrypoints.

## Cleanup Status

- The invalid DNO Codex task bound to
  `C:\Users\ljy87\Documents\Codex\2026-07-25\d-documents-trainer-dno-reset-checkout`
  was archived.
- Its temporary session directory and two other empty Framework handoff
  directories remain physically present because the local deletion policy
  rejected filesystem removal. They contain no project Git roots.
- Root-level `_cmake_dino_*`, `_depcheck_dino_*`, and `.codegraph` directories
  are ignored generated caches. They are cleanup candidates, but were not
  deleted after the same policy rejected recursive removal.
- `dino_dll_src_link` is a valid junction to the DNO DLL source and must be
  retained.
- Historical AppUI release notes, Keygen compatibility applications, and DNO
  legacy bridge/SDK material remain until the owning project explicitly
  classifies them as archival.

## Next Maintenance Entrypoints

- DNO: `Diplomacy Is Not An Option\Trainer UI\PROJECT_ROADMAP.md`
- DNO boundaries: `Diplomacy Is Not An Option\Trainer UI\PROJECT_BOUNDARY_AND_RECOVERY_BASELINE.md`
- DNO DLL: `Diplomacy Is Not An Option\Trainer UI\DLL注入版\README.md`
- AppUI: `通用项目\Trainer UI\Unified AppUI\README.md` and `源码\UnifiedAppUI.sln`
- Keygen: `通用项目\Trainer UI\Unified Keygen\源码\docs\two-endpoint-roadmap.md`
- Framework: `通用项目\Trainer UI\Unified Trainer Framework\README.md`

Any future feature task should be dispatched to the owning project above,
not implemented in this root repository.
