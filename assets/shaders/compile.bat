@echo off
:: Enable ANSI escape sequences for colors (works in Windows 10+)
for /f "tokens=2 delims=:." %%a in ('ver') do if %%a geq 10 (
  >nul 2>&1 reg query HKCU\Console
)

chcp 65001

echo =====================================================
echo            Compiling Shaders with DXC
echo =====================================================
echo.

echo Compiling Mesh Shader...
dxc -T ms_6_9 -E msmain -fspv-debug=vulkan-with-source -spirv -fvk-use-scalar-layout -fspv-target-env=vulkan1.3 -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshMs.spv vkMesh.hlsl
if %errorlevel% neq 0 (
    echo Mesh shader compilation failed!
    pause
) else (
    echo Mesh shader compiled successfully.
)

echo.

echo Compiling Pixel Shader...
dxc -T ps_6_9 -E psmain -fspv-debug=vulkan-with-source -spirv -fvk-use-scalar-layout -fspv-target-env=vulkan1.3 -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshPs.spv vkMesh.hlsl
if %errorlevel% neq 0 (
    echo Pixel shader compilation failed!
    pause
) else (
    echo Pixel shader compiled successfully.
)

echo.

echo Compiling Vertex line Shader...
dxc -T vs_6_9 -E vsmain -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkLineVs.spv vkLine.hlsl
if %errorlevel% neq 0 (
    echo Vertex line Shader compilation failed!
    pause
) else (
    echo Vertex line Shader compiled successfully.
)

echo.

echo Compiling Pixel Line Shader...
dxc -T ps_6_9 -E psmain -fspv-debug=vulkan-with-source -spirv -Fo -fvk-use-scalar-layout -Fo vkCompiled/vkLinePs.spv vkLine.hlsl
if %errorlevel% neq 0 (
    echo Pixel Line Shader compilation failed!
    pause
) else (
    echo Pixel Line Shader compiled successfully.
)

echo.

echo Compiling Accumulation Mesh Shader...
dxc -T ms_6_9 -E msmain -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshAccumilationMs.spv vkAccumilation.hlsl
if %errorlevel% neq 0 (
    echo Mesh shader compilation failed!
    pause
) else (
    echo Mesh shader compiled successfully.
)

echo.

echo Compiling Accumulation Pixel Shader...
dxc -T ps_6_9 -E psmain -fspv-debug=vulkan-with-source -spirv -fvk-use-scalar-layout -Fo vkCompiled/vkMeshAccumilationPs.spv vkAccumilation.hlsl
if %errorlevel% neq 0 (
    echo Pixel shader compilation failed!
    pause
) else (
    echo Pixel shader compiled successfully.
)

echo.

echo Compiling Composite Mesh Shader...
dxc -T ms_6_9 -E msmain -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshCompositeMs.spv vkComposite.hlsl
if %errorlevel% neq 0 (
    echo Mesh shader compilation failed!
    pause
) else (
    echo Mesh shader compiled successfully.
)

echo.

echo Compiling Composite Pixel Shader...
dxc -T ps_6_9 -E psmain -fspv-debug=vulkan-with-source -spirv -fvk-use-scalar-layout -Fo vkCompiled/vkMeshCompositePs.spv vkComposite.hlsl
if %errorlevel% neq 0 (
    echo Pixel shader compilation failed!
    pause
) else (
    echo Pixel shader compiled successfully.
)

echo.

echo Compiling Composite Task Shader...
dxc -T as_6_9 -E asmain -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshCompositeAs.spv vkComposite.hlsl
if %errorlevel% neq 0 (
    echo Task shader compilation failed!
    pause
) else (
    echo Task shader compiled successfully.
)

echo.

echo Compiling HZB Compute Shader...
dxc -T cs_6_9 -E main -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkHzbCs.spv vkComputeHZB.hlsl
if %errorlevel% neq 0 (
    echo HZB Compute Shader compilation failed!
    pause
) else (
    echo HZB Compute Shader compiled successfully.
)

echo.

echo Compiling Compute Culling Mesh Shader...
dxc -T cs_6_9 -E main -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkComputeCullingMesh.spv vkComputeCullingMesh.hlsl
if %errorlevel% neq 0 (
    echo Compute Culling Shader compilation failed!
    pause
) else (
    echo Compute Culling Shader compiled successfully.
)

echo.

echo Compiling Compute Culling Meshlet Shader...
dxc -T cs_6_9 -E main -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkComputeCullingMeshlet.spv vkComputeCullingMeshlet.hlsl
if %errorlevel% neq 0 (
    echo Compute Culling Shader compilation failed!
    pause
) else (
    echo Compute Culling Shader compiled successfully.
)

echo.

echo Compiling Voxel Mesh Shader...
dxc -T ms_6_9 -E msmain -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkVoxelizationMs.spv vkVoxelization.hlsl
if %errorlevel% neq 0 (
    echo Voxel Mesh Shader compilation failed!
    pause
) else (
    echo Voxel Mesh Shader compiled successfully.
)

echo.

echo Compiling Voxel Pixel Shader...
dxc -T ps_6_9 -E psmain -fspv-debug=vulkan-with-source -spirv -fvk-use-scalar-layout -Fo vkCompiled/vkVoxelizationPs.spv vkVoxelization.hlsl
if %errorlevel% neq 0 (
    echo Voxel Pixel compilation failed!
    pause
) else (
    echo Voxel Pixel compiled successfully.
)

echo.

echo Compiling Voxel RayMarching Mesh Shader...
dxc -T ms_6_9 -E msmain -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshVoxelRayMarchMs.spv vkVoxelRayMarch.hlsl
if %errorlevel% neq 0 (
    echo Voxel RayMarching Mesh Shader compilation failed!
    pause
) else (
    echo Voxel RayMarching Mesh Shader compiled successfully.
)

echo.

echo Compiling Voxel RayMarching Pixel Shader...
dxc -T ps_6_9 -E psmain -fspv-debug=vulkan-with-source -spirv -fvk-use-scalar-layout -Fo vkCompiled/vkMeshVoxelRayMarchPs.spv vkVoxelRayMarch.hlsl
if %errorlevel% neq 0 (
    echo Voxel Pixel RayMarching compilation failed!
    pause
) else (
    echo Voxel Pixel RayMarching compiled successfully.
)

echo.

echo Compiling Voxel RayMarching Task Shader...
dxc -T as_6_9 -E asmain -fspv-debug=vulkan-with-source -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshVoxelRayMarchAs.spv vkVoxelRayMarch.hlsl
if %errorlevel% neq 0 (
    echo Voxel Voxel RayMarching Task compilation failed!
    pause
) else (
    echo Voxel Voxel RayMarching Task compiled successfully.
)

echo.

echo Compiling Light job generation shader...
dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkLightJobGeneration.spv vkLightJobGeneration.hlsl
if %errorlevel% neq 0 (
    echo Light job generation shader compilation failed!
    pause
) else (
    echo Light job generation shader compiled successfully.
)

echo.

echo Compiling Active cells compact shader...
dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkCompactActiveLightCells.spv vkCompactActiveLightCells.hlsl
if %errorlevel% neq 0 (
    echo Active cells compact shader compilation failed!
    pause
) else (
    echo Active cells compact shader compiled successfully.
)

echo.

echo Compiling Node offset fill shader...
dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkCellNodeInitialization.spv vkCellNodeInitialization.hlsl
if %errorlevel% neq 0 (
    echo Node offset fill shader compilation failed!
    pause
) else (
    echo Node offset fill shader compiled successfully.
)

echo.

echo Compiling Node fill shader...
dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkLightNodeFill.spv vkLightNodeFill.hlsl
if %errorlevel% neq 0 (
    echo Node fill shader compilation failed!
    pause
) else (
    echo Node fill shader compiled successfully.
)

echo.

pause
