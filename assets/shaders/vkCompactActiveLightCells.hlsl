//  dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkCompactActiveLightCells.spv vkCompactActiveLightCells.hlsl
//  add -fspv-debug=vulkan-with-source flag only for debug.
#include "common.hlsl"

[numthreads(CULLING_THREAD_COUNT, 1, 1)]
void main(
    uint gid : SV_GroupID,
    uint gtid : SV_GroupThreadID,
    uint dtid : SV_DispatchThreadID
)
{
    if (gid + 1 >= push.lightJobBufferSize)
        return;
    
    lightJob job = lightJobBuffer[push.frameIndex][gid + 1];
    
    job.startCell += gtid;
    
    if (gtid >= job.cellCount)
        return;
    
    uint2 lightOffsetType = unpackUint24Uint8(job.lightTypeOffset);

    pointLight pl = pointLightsBuffer[push.frameIndex][lightOffsetType.x];
    
    float3 plMax = pl.light.xyz + pl.light.w;
    float3 plMin = pl.light.xyz - pl.light.w;
    
    float lightGridBorder = float(push.lightGridExtent) / 2.0f;
    
    float3 gridMin = float3(-lightGridBorder, -lightGridBorder, -lightGridBorder);
    float3 gridMax = float3(lightGridBorder, lightGridBorder, lightGridBorder);
    
    // Light grid is around camera -> move lights sources.
    plMin -= drawData[push.frameIndex].cameraPos;
    plMax -= drawData[push.frameIndex].cameraPos;
    
    plMax = clamp(plMax, gridMin, gridMax);
    plMin = clamp(plMin, gridMin, gridMax);

    int halfCells = int(push.lightGridExtent / push.lightCellSize) / 2;

    int3 lightGridMin = clamp(int3(floor(plMin / float(push.lightCellSize))), -halfCells, halfCells - 1);
    int3 lightGridMax = clamp(int3(floor(plMax / float(push.lightCellSize))), -halfCells, halfCells - 1);
    int3 n = int3(lightGridMax - lightGridMin + 1);
 
    n = int3(job.startCell % n.x, (job.startCell / n.x) % n.y, job.startCell / (n.x * n.y));
    
    n += lightGridMin;
    
    float3 gridWorldMax = float3((n + 1) * int(push.lightCellSize)) + drawData[push.frameIndex].cameraPos;
    float3 gridWorldMin = float3(n * int(push.lightCellSize)) + drawData[push.frameIndex].cameraPos;
    
    float3 closest = clamp(pl.light.xyz, gridWorldMin, gridWorldMax);
    float3 d = closest - pl.light.xyz;
    bool visible = length(d) <= pl.light.w;
    
    if (!visible)
        return;
    
    uint gridOffset = gridPointToOffset(push.lightGridExtent, push.lightCellSize, n);
    
    uint prevVal = 0;
    InterlockedAdd(lightCellBuffer[push.frameIndex][gridOffset].lightCount, 1, prevVal);
    
    if (prevVal == 0)
    {
        uint waveVisible = WaveActiveCountBits(visible);
        uint laneSlot = WavePrefixCountBits(visible);
    
        uint groupBase = 0;
        if (WaveIsFirstLane() && waveVisible > 0)
            InterlockedAdd(activeCellsBuffer[push.frameIndex][3], waveVisible, groupBase);
    
        groupBase = WaveReadLaneFirst(groupBase);
        
        activeCellsBuffer[push.frameIndex][5 + groupBase + laneSlot] = gridOffset;
        
        if ((groupBase + laneSlot) % CULLING_THREAD_COUNT == 0)
            InterlockedAdd(activeCellsBuffer[push.frameIndex][0], 1);
    }
}