//  dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkLightJobGeneration.spv vkLightJobGeneration.hlsl
//  add -fspv-debug=vulkan-with-source flag only for debug.
#include "common.hlsl"

[numthreads(CULLING_THREAD_COUNT, 1, 1)]
void main(uint dtid : SV_DispatchThreadID)
{
    if (dtid >= push.lightCount)
        return;
    
    perDrawData dData = drawData[push.frameIndex];
    pointLight pl = pointLightsBuffer[push.frameIndex][dtid];

    int3 plGridMax = worldPointToGridPoint(push.lightGridExtent, push.lightCellSize, pl.light.xyz + pl.light.w, dData.cameraPos);
    int3 plGridMin = worldPointToGridPoint(push.lightGridExtent, push.lightCellSize, pl.light.xyz - pl.light.w, dData.cameraPos);

    int halfCellsPerAxis = push.lightGridExtent / push.lightCellSize / 2;
    
    if (any(plGridMax < -halfCellsPerAxis) || any(plGridMin >= halfCellsPerAxis))
        return;
    
    // Minux one because 47, 47, 47 is upper bound.
    plGridMax = min(plGridMax, halfCellsPerAxis - 1);
    plGridMin = max(plGridMin, -halfCellsPerAxis);
    
    // + 1 => 47 is upper bound.
    uint3 numberOfCells = uint3(plGridMax - plGridMin + 1);
    uint cellsCount = numberOfCells.x * numberOfCells.y * numberOfCells.z;
    uint jobCount = (cellsCount + CULLING_THREAD_COUNT - 1) / CULLING_THREAD_COUNT;
    
    uint base;
    InterlockedAdd(lightJobBuffer[push.frameIndex][0].lightTypeOffset, jobCount, base);

    for (uint i = 0; i < jobCount; i++)
    {
        lightJob job;
        job.lightTypeOffset = packUint24Uint8(dtid, POINT_LIGHT_TYPE);
        job.startCell = i * CULLING_THREAD_COUNT;
        job.cellCount = min(CULLING_THREAD_COUNT, cellsCount - i * CULLING_THREAD_COUNT);

        if (base + i + 1 < push.lightJobBufferSize)
            lightJobBuffer[push.frameIndex][base + i + 1] = job;
        else
            break;
    }
}