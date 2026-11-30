---
name: build-and-verify
description: Configure and build Caelum using Visual Studio 2022 bundled CMake/Ninja and verify the executable.
---

# Build and Verify

1. Ensure VS 2022 bundled CMake and Ninja are on `PATH` (or invoke them from `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\`).
2. Configure:
   ```powershell
   cmake --preset vs2022-debug
   ```
   (Or `ninja-debug` inside a VS 2022 Developer PowerShell.)
3. Build:
   ```powershell
   cmake --build --preset vs2022-debug
   ```
4. Verify the binary runs cleanly (e.g. smoke-test launch with `--smoke-test` which initializes DX12 + ImGui, renders a frame, and exits cleanly with code 0).
