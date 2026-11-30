cmake_minimum_required(VERSION 3.24)

project(Caelum LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT DEFINED FETCHCONTENT_BASE_DIR)
    set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/_build/_deps" CACHE PATH "FetchContent cache directory")
endif()
if(EXISTS "${FETCHCONTENT_BASE_DIR}/imgui-src/imgui.h")
    set(FETCHCONTENT_FULLY_DISCONNECTED ON)
endif()

include(FetchContent)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        docking
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

# Core ImGui + Win32 platform backend (graphics-API-agnostic)
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_compile_features(imgui PUBLIC cxx_std_17)

# Isolated DirectX 12 RHI backend (sole target linking d3d12/dxgi and imgui_impl_dx12)
add_library(caelum_rhi_dx12 STATIC
    src/rhi/dx12/Dx12CommandContext.cpp
    src/rhi/dx12/Dx12CommandQueue.cpp
    src/rhi/dx12/Dx12ComputePipeline.cpp
    src/rhi/dx12/Dx12ConstantBuffer.cpp
    src/rhi/dx12/Dx12DescriptorHeap.cpp
    src/rhi/dx12/Dx12Device.cpp
    src/rhi/dx12/Dx12GpuProfiler.cpp
    src/rhi/dx12/Dx12ImGuiBackend.cpp
    src/rhi/dx12/Dx12SwapChain.cpp
    src/rhi/dx12/Dx12Texture.cpp
    src/rhi/dx12/Dx12TextureUploadBuffer.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp
)
target_include_directories(caelum_rhi_dx12 PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)
target_compile_definitions(caelum_rhi_dx12 PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)
if(MSVC)
    target_compile_options(caelum_rhi_dx12 PRIVATE /W4 /permissive- /utf-8)
endif()
target_link_libraries(caelum_rhi_dx12 PRIVATE
    imgui
    d3d12
    dxgi
    dxguid
)

add_executable(Caelum WIN32
    src/main.cpp
    src/app/Win32Window.cpp
    src/app/Application.cpp
    src/core/LogBuffer.cpp
    src/core/PngImageWriter.cpp
    src/model/CloudSandboxSession.cpp
    src/model/CloudPresetLibrary.cpp
    src/model/VerticalProfileCurve.cpp
    src/rhi/RhiFactory.cpp
    src/shader/DxcCompiler.cpp
    src/shader/ShaderHotReloader.cpp
    src/render/ViewportCamera.cpp
    src/render/CloudFramePipeline.cpp
    src/render/NoiseVolumeGeneratorPass.cpp
    src/render/WeatherMapPass.cpp
    src/render/VerticalProfileLutPass.cpp
    src/render/AtmosphereLutPass.cpp
    src/render/CloudRaymarchPass.cpp
    src/render/BloomPass.cpp
    src/render/TonemapPass.cpp
    src/bake/CloudVolumeBaker.cpp
    src/bake/CaelumVolumeSerializer.cpp
    src/bake/VolumeDdsWriter.cpp
    src/ui/ImGuiLayer.cpp
    src/ui/DockLayoutBuilder.cpp
    src/ui/TutorialController.cpp
    src/ui/AuthoringWorkspaceUi.cpp
    src/ui/widgets/VerticalProfileCurveWidget.cpp
    src/ui/panels/GenerativePresetsPanel.cpp
    src/ui/panels/CloudWeatherMapPanel.cpp
    src/ui/panels/VerticalProfilePanel.cpp
    src/ui/panels/ViewportPanel.cpp
    src/ui/panels/CloudLightingPanel.cpp
    src/ui/panels/AtmosphereSunPanel.cpp
    src/ui/panels/PostProcessPanel.cpp
    src/ui/panels/DiagnosticsLogsPanel.cpp
)

target_include_directories(Caelum PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(Caelum PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

if(MSVC)
    target_compile_options(Caelum PRIVATE /W4 /permissive- /utf-8)
endif()

target_link_libraries(Caelum PRIVATE
    caelum_rhi_dx12
    imgui
    dxcompiler
    user32
    gdi32
    shell32
    ole32
    windowscodecs
)

# Copy dxcompiler.dll and dxil.dll from Windows SDK next to the executable if available
if(DEFINED ENV{WindowsSdkDir} AND DEFINED ENV{WindowsSDKVersion})
    string(REPLACE "\\" "/" _winsdk_dir "$ENV{WindowsSdkDir}")
    string(REPLACE "\\" "" _winsdk_ver "$ENV{WindowsSDKVersion}")
    set(_winsdk_bin "${_winsdk_dir}bin/${_winsdk_ver}/x64")
else()
    file(GLOB _winsdk_bins "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
    list(SORT _winsdk_bins)
    list(REVERSE _winsdk_bins)
    list(GET _winsdk_bins 0 _winsdk_bin)
endif()

if(EXISTS "${_winsdk_bin}/dxcompiler.dll")
    add_custom_command(TARGET Caelum POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${_winsdk_bin}/dxcompiler.dll"
            "$<TARGET_FILE_DIR:Caelum>/dxcompiler.dll"
        COMMENT "Copying dxcompiler.dll from Windows SDK"
    )
endif()
if(EXISTS "${_winsdk_bin}/dxil.dll")
    add_custom_command(TARGET Caelum POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${_winsdk_bin}/dxil.dll"
            "$<TARGET_FILE_DIR:Caelum>/dxil.dll"
        COMMENT "Copying dxil.dll from Windows SDK"
    )
endif()
