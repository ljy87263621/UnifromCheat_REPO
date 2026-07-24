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
| Trainer management | `D:\Documents\Trainer` | same path | `Unified_AppUI`, `aa59415` |
| DNO | `D:\Documents\Trainer\Diplomacy Is Not An Option` | same path | `main`, `dffff34` |
| Unified AppUI | `D:\Documents\Trainer\通用项目\Trainer UI\Unified AppUI` | `D:\Documents\Trainer` | managed by root workspace |
| Unified Keygen | `D:\Documents\Trainer\通用项目\Trainer UI\Unified Keygen` | same path | `main`, `0e8239d` |
| Unified Trainer Framework | `D:\Documents\Trainer\通用项目\Trainer UI\Unified Trainer Framework` | same path | `main`, `e3efa46` |

The root management repository is clean and ahead of its configured remote by
three commits after this local handoff checkpoint. DNO and Unified Keygen were
clean and ahead by two commits at the same checkpoint. No remote push is
implied.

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
- AppUI: `通用项目\Trainer UI\Unified AppUI\README.md` and `源码\UnifiedAppUI.sln`
- Keygen: `通用项目\Trainer UI\Unified Keygen\源码\docs\two-endpoint-roadmap.md`
- Framework: `通用项目\Trainer UI\Unified Trainer Framework\README.md`

Any future feature task should be dispatched to the owning project above,
not implemented in this root repository.
