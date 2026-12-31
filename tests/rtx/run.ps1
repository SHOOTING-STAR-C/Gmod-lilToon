# Run against a patched RTX checkout. Pass -Dll to test a full runtime with its dependencies.
param(
    [Parameter(Mandatory)][string]$RtxRepo,
    [string]$Tree = "$RtxRepo/out/runtime-source",
    [string]$Dll
)
$ErrorActionPreference = "Stop"
$runtime = (Resolve-Path $Tree).Path
$native = (Resolve-Path "$PSScriptRoot/../../src/native/rtx").Path
$render = "$runtime/src/dxvk/rtx_render"
# Git may check out the header with different line endings in each repository.
$runtimeHeader = (Get-Content -Raw -Encoding UTF8 "$render/rtx_liltoon_api.h").Replace("`r`n", "`n")
$shaderHeader = (Get-Content -Raw -Encoding UTF8 "$native/rtx_liltoon_api.h").Replace("`r`n", "`n")
if ($runtimeHeader -cne $shaderHeader) {
    throw "The lilToon and runtime ABI headers differ."
}
if ($Dll) { $Dll = (Resolve-Path $Dll).Path }
Import-Module "$RtxRepo/tools/lib/VsDevEnv.psm1"
Enter-VsDevEnv | Out-Null
$work = New-Item -ItemType Directory -Force -Path "$PSScriptRoot/../../build/rtx-tests"
Push-Location $work
try {
    if (!$Dll) {
        cl.exe /nologo /std:c++17 /EHsc /utf-8 /LD "$render/rtx_fork_liltoon.cpp" /link /OUT:d3d9.dll
        if ($LASTEXITCODE) { throw "Failed to build the test DLL" }
        $Dll = "$work/d3d9.dll"
    }
    cl.exe /nologo /std:c++17 /EHsc /utf-8 "/I$native" "/I$render" "$PSScriptRoot/probe.cpp"
    if ($LASTEXITCODE) { throw "Failed to build the ABI probe" }
    & ./probe.exe $Dll
    if ($LASTEXITCODE) { throw "ABI test failed" }

    & "$runtime/external/slang/slangc.exe" "$PSScriptRoot/liltoon_gpu.slang" -entry main -stage compute -target spirv -emit-spirv-directly -I "$runtime/src/dxvk/shaders/rtx/concept/surface_material" -o liltoon_gpu.spv
    if ($LASTEXITCODE) { throw "Shader compilation failed" }
    & "$runtime/external/spirv_tools/spirv-val.exe" liltoon_gpu.spv
    if ($LASTEXITCODE) { throw "SPIR-V validation failed" }
    cl.exe /nologo /std:c++17 /EHsc /utf-8 "/I$runtime/include/vulkan/include" "$PSScriptRoot/liltoon_gpu.cpp" "$runtime/lib/vulkan-1.lib"
    if ($LASTEXITCODE) { throw "Failed to build the Vulkan test" }
    & ./liltoon_gpu.exe
    if ($LASTEXITCODE) { throw "Vulkan material test failed" }
} finally {
    Pop-Location
}
