# Caelum — Project Instructions

This repository is shared across Antigravity and Codex. Follow these rules in every session.

## Language & Build Standard
- **C++17** (`CMAKE_CXX_STANDARD 17`, no C++20/23 features).
- **Build system**: CMake + `CMakePresets.json` with Visual Studio 2022 / Ninja.
- **Graphics API**: Multi-backend RHI (`caelum::rhi`) with DirectX 12 implementation isolated in `src/rhi/dx12/` (`caelum_rhi_dx12`) + DXC (Shader Model 6.x) from the installed Windows SDK.
- **UI**: Dear ImGui (`docking` branch) fetched via CMake `FetchContent`.

## Code Architecture & Cleanliness Rules
1. **1,000-line limit**: Keep every source/header/shader file strictly under 1,000 lines. Refactor early before a file grows large.
2. **Single Responsibility (1 File, 1 Class, 1 Responsibility)**: Aim for one focused class per `.h`/`.cpp` pair with a clear single responsibility.
3. **Strict RHI boundary**: Keep all graphics-API-specific headers and types (`d3d12.h`, `dxgi*.h`, `imgui_impl_dx12.h`, future `vulkan.h`) strictly inside `src/rhi/<backend>/`. Never leak backend types into `src/app/`, `src/render/`, `src/bake/`, or `src/ui/`.
4. **Hierarchical namespaces**: Mirror directory structure with `caelum::core`, `caelum::model`, `caelum::rhi`, `caelum::rhi::dx12`, `caelum::shader`, `caelum::render`, `caelum::bake`, `caelum::ui`, `caelum::app`.
5. **Clean resource lifetimes**: Use RAII (`std::unique_ptr`, `Microsoft::WRL::ComPtr`) and explicit GPU synchronization before releasing or resizing frame resources.

## Workspace & Artifact Hygiene
- **Never commit or delete `_local/`**: `_local/` holds user-provided reference materials (e.g., `_local/pdf/`).
- **Disposable directories**:
  - `_build/` — All CMake build trees, Ninja/VS outputs, and `FetchContent` caches (`_build/_deps/`).
  - `_artifacts/` — All AI-generated temporary logs, captures, scratch outputs, and intermediate artifacts.
- Use `scripts/clean.ps1` to purge `_build/` and `_artifacts/` regularly.

## Key Directories
- `src/core/` — Math, logging, Win32 HRESULT helper, PNG image writer (`caelum::core`)
- `src/model/` — Authoring parameters, presets, sandbox session, vertical profile curve (`caelum::model`)
- `src/rhi/` — Graphics-API-agnostic RHI interfaces (`IDevice`, `ICommandContext`, `ITexture`, `ISwapChain`, etc.) (`caelum::rhi`)
- `src/rhi/dx12/` — DirectX 12 RHI backend + ImGui DX12 backend (`caelum::rhi::dx12`)
- `src/shader/` — `IShaderCompiler` interface, DXC implementation, hot reloader (`caelum::shader`)
- `src/render/` — Volumetric cloud, atmosphere, bloom, tonemap passes & frame pipeline (`caelum::render`)
- `src/bake/` — Offline 3D cloud volume baker, `.cvol` serializer, 3D DDS writer (`caelum::bake`)
- `src/ui/` — ImGui docking host, panels, and widgets (`caelum::ui`)
- `src/app/` — Win32 window and application loop (`caelum::app`)
- `shaders/` — HLSL shaders (SM 6.x)
- `scripts/` — Maintenance and cleanup scripts
- `.agents/` — Shared rules and skills for Antigravity and Codex
