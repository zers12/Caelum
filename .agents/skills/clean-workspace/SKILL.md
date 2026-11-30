---
name: clean-workspace
description: Safely clean disposable _build/ and _artifacts/ directories without touching _local/ or source files.
---

# Clean Workspace

Run `scripts/clean.ps1` from the repository root:

- Preview what would be deleted:
  ```powershell
  .\scripts\clean.ps1 -DryRun
  ```
- Delete both `_build/` and `_artifacts/`:
  ```powershell
  .\scripts\clean.ps1
  ```
- Delete only build outputs or only AI artifacts:
  ```powershell
  .\scripts\clean.ps1 -BuildOnly
  .\scripts\clean.ps1 -ArtifactsOnly
  ```

`_local/` is never touched by this script.
