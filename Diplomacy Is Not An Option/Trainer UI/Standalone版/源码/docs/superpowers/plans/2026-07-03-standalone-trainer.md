# Standalone Trainer Migration Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a standalone Qt GUI trainer for `Diplomacy is Not an Option` that no longer depends on Cheat Engine and can locate patch points across compatible game versions.

**Architecture:** The first backend is an external Windows process-memory patcher that reproduces the current CE Auto Assembler hooks with remote code caves. Feature addresses resolve through PE-backed AOB signatures with RVA hints, so fixed offsets are only a fallback and not the primary adaptation mechanism. The GUI talks to a backend facade, leaving room for a future injected DLL + IPC backend.

**Tech Stack:** Python 3.13, ctypes Win32 APIs, psutil, pytest, PySide6 with a PyQt-compatible import wrapper.

---

### Task 1: Core Signature and PE Utilities

**Files:**
- Create: `src/dino_trainer/signature.py`
- Create: `src/dino_trainer/pe_image.py`
- Test: `tests/test_signature.py`

- [ ] **Step 1: Write failing tests**

```python
from dino_trainer.signature import Pattern, choose_nearest_match


def test_pattern_scan_supports_wildcards():
    pattern = Pattern.parse("48 8B ?? 90")
    assert pattern.find_all(bytes.fromhex("90 48 8B 11 90 48 8B 22 91")) == [1]


def test_choose_nearest_match_uses_anchor_and_hint():
    assert choose_nearest_match([0x1000, 0x2000, 0x3000], anchor_offset=0x10, rva_hint=0x2010) == 0x2010
```

- [ ] **Step 2: Run tests and verify they fail**

Run: `D:\Environment\Python\Python313\python.exe -m pytest tests/test_signature.py -q`
Expected: FAIL because `dino_trainer.signature` does not exist.

- [ ] **Step 3: Implement `Pattern`, PE section parsing, and nearest-match selection**

`Pattern.parse()` must accept hex bytes plus `?` / `??` wildcards. `find_all()` returns start offsets in a byte buffer. `choose_nearest_match()` returns the resolved anchor RVA nearest the feature's current known RVA.

- [ ] **Step 4: Run tests and verify pass**

Run: `D:\Environment\Python\Python313\python.exe -m pytest tests/test_signature.py -q`
Expected: PASS.

### Task 2: Feature Specs and x64 Stub Builder

**Files:**
- Create: `src/dino_trainer/features.py`
- Create: `src/dino_trainer/x64.py`
- Test: `tests/test_features.py`
- Test: `tests/test_x64.py`

- [ ] **Step 1: Write failing tests**

Tests must verify current feature names, original bytes, non-unique signature handling for crystal/coin, rel32 jump encoding, and RIP-relative register capture encodings.

- [ ] **Step 2: Run tests and verify they fail**

Run: `D:\Environment\Python\Python313\python.exe -m pytest tests/test_features.py tests/test_x64.py -q`
Expected: FAIL because feature modules do not exist.

- [ ] **Step 3: Implement feature specs**

Define current resources and research specs:
food `26B149`, wood `1BE8C6`, stone `1BE9A3`, iron `26B069`, crystal `20CF0B`, coin `22960B`, research `6D9D1F`. Store original bytes and PE-backed AOB signatures. Mark ambiguous signatures as valid when nearest-RVA selection is required.

- [ ] **Step 4: Implement x64 helpers**

Provide near jump encoding, NOP padding, `mov [rip+disp32], r64` capture helpers, and code-cave stub generation for capture hooks plus instant-research hooks.

- [ ] **Step 5: Run tests and verify pass**

Run: `D:\Environment\Python\Python313\python.exe -m pytest tests/test_features.py tests/test_x64.py -q`
Expected: PASS.

### Task 3: Windows External Backend

**Files:**
- Create: `src/dino_trainer/winmem.py`
- Create: `src/dino_trainer/backend.py`
- Test: `tests/test_backend_offline.py`

- [ ] **Step 1: Write failing tests**

Tests must resolve all feature RVAs from the on-disk `lib_burst_generated.dll`, including ambiguous signatures, without attaching to the game.

- [ ] **Step 2: Run tests and verify fail**

Run: `D:\Environment\Python\Python313\python.exe -m pytest tests/test_backend_offline.py -q`
Expected: FAIL because backend does not exist.

- [ ] **Step 3: Implement process attach and module discovery**

Use Toolhelp module enumeration and ctypes memory APIs. Do not depend on Cheat Engine. Provide read/write/protect/allocate-near/free helpers and process suspend/resume wrappers.

- [ ] **Step 4: Implement trainer facade**

The facade resolves features from disk PE signatures, enables/disables hooks, reads captured slots, writes resource values, and reports ambiguous signature counts.

- [ ] **Step 5: Run tests and verify pass**

Run: `D:\Environment\Python\Python313\python.exe -m pytest tests/test_backend_offline.py -q`
Expected: PASS.

### Task 4: Qt GUI

**Files:**
- Create: `src/dino_trainer/qt_compat.py`
- Create: `src/dino_trainer/gui.py`
- Create: `src/dino_trainer/__main__.py`

- [ ] **Step 1: Implement Qt compatibility imports**

Try PyQt6, PyQt5, then PySide6. Expose `QtCore`, `QtWidgets`, and `Signal`.

- [ ] **Step 2: Build the main trainer window**

The first screen must be the usable trainer: process status, module/signature status, hook toggles, resource inputs, research controls, and a compact log panel.

#### GUI information architecture update

The sidebar must expose only top-level workflow pages:

- `Overview`
- `Features`
- `Logs`

`Resources` and `Research` are no longer top-level pages. They are submodules inside the `Features` page, shown together with the resource-capture Hook module. The `Features` page must not show module base/RVA base text in its section caption; base address details remain in the top process status strip where they belong.

This keeps the navigation focused on user workflow rather than backend implementation layers:

- Feature page: resource capture, resource read/write, research controls.
- Overview page: compact status and summary.
- Logs page: diagnostic history.

- [ ] **Step 3: Wire GUI to backend facade**

Attach to process, resolve signatures, enable/disable hooks, write values, and refresh captured addresses. Keep all target-memory writes behind explicit buttons or checked toggles.

### Task 5: Verification

**Files:**
- Modify: `README.md`
- Modify: `pyproject.toml`

- [ ] **Step 1: Run unit tests**

Run: `D:\Environment\Python\Python313\python.exe -m pytest -q`
Expected: all tests pass.

- [ ] **Step 2: Run import smoke test**

Run: `D:\Environment\Python\Python313\python.exe -m dino_trainer --help`
Expected: CLI help or GUI launch path prints without import errors.

- [ ] **Step 3: Run live read-only status check**

With the game running, run a backend status command that attaches and resolves signatures but does not patch memory.
Expected: game PID found, `lib_burst_generated.dll` found, all feature specs resolved.

### Future Stage: DLL Hook Backend

Add a C++ DLL backend only after the Python external backend is stable. The DLL will host the same hook specs, expose a named pipe protocol, and let the Qt GUI choose between `external` and `dll-ipc` backends.

### Self-Review

Spec coverage: CE independence is covered by Tasks 3-4; PyQt-style GUI is covered by Task 4; cross-version logic is covered by Tasks 1-3; future DLL Hook migration is captured as a separate stage.

Placeholder scan: no task uses TBD or unspecified files.

Type consistency: feature specs resolve to RVAs, backend converts RVAs to process addresses, GUI calls only the backend facade.
