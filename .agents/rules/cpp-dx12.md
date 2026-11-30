# C++17 & DirectX 12 Coding Rules

- Target **C++17** strictly (`std::optional`, `std::string_view`, `std::filesystem`, structured bindings are fine; avoid C++20 concepts, `std::span`, `std::format`, ranges).
- **1 file <= 1,000 lines**: Split helpers or subcomponents into dedicated files well before reaching 1,000 lines.
- **1 file = 1 class = 1 responsibility**: Avoid monolithic "Manager" or "Renderer" classes that mix device creation, swapchain, UI, and pass logic.
- Always check `HRESULT` with a lightweight helper (`DX_CHECK` / `ThrowIfFailed`) and enable the D3D12 Debug Layer + `ID3D12InfoQueue` in Debug builds.
- Never place build outputs or temporary AI artifacts outside `_build/` and `_artifacts/`.
