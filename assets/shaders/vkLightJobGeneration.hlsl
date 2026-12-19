//  dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkLightJobGeneration.spv vkLightJobGeneration.hlsl
//  add -fspv-debug=vulkan-with-source flag only for debug.
#include "common.hlsl"

[numthreads(CULLING_THREAD_COUNT, 1, 1)]
void main(uint dtid : SV_DispatchThreadID)
{
    if (dtid >= push.lightCount)
        return;
    
    pointLight pl = pointLightsBuffer[push.frameIndex][dtid];

    float3 plMax = pl.light.xyz + pl.light.w;
    float3 plMin = pl.light.xyz - pl.light.w;
    
    float lightGridBorder = float(push.lightGridExtent) / 2.0f;
    
    float3 gridMin = float3(-lightGridBorder, -lightGridBorder, -lightGridBorder);
    float3 gridMax = float3(lightGridBorder, lightGridBorder, lightGridBorder);
    
    // Light grid is around camera -> move lights sources.
    plMin -= drawData[push.frameIndex].cameraPos;
    plMax -= drawData[push.frameIndex].cameraPos;
    
    if (any(plMin > gridMax) || any(plMax < gridMin))
        return;
    
    plMax = clamp(plMax, gridMin, gridMax);
    plMin = clamp(plMin, gridMin, gridMax);

    int halfCells = int(push.lightGridExtent / push.lightCellSize) / 2;

    int3 lightGridMin = clamp(int3(floor(plMin / float(push.lightCellSize))), -halfCells, halfCells - 1);
    int3 lightGridMax = clamp(int3(floor(plMax / float(push.lightCellSize))), -halfCells, halfCells - 1);
    
    uint3 n = uint3(lightGridMax - lightGridMin + 1);
    uint cellsCount = n.x * n.y * n.z;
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