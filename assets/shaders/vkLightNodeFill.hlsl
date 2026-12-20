//  dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkLightNodeFill.spv vkLightNodeFill.hlsl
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

    perDrawData dData = drawData[push.frameIndex];
    pointLight pl = pointLightsBuffer[push.frameIndex][lightOffsetType.x];
    
    int3 plGridMax = worldPointToGridPoint(push.lightGridExtent, push.lightCellSize, pl.light.xyz + pl.light.w, dData.cameraPos);
    int3 plGridMin = worldPointToGridPoint(push.lightGridExtent, push.lightCellSize, pl.light.xyz - pl.light.w, dData.cameraPos);

    int halfCellsPerAxis = push.lightGridExtent / push.lightCellSize / 2;
    
    plGridMax = min(plGridMax, halfCellsPerAxis - 1);
    plGridMin = max(plGridMin, -halfCellsPerAxis);
    
    int3 numberOfCells = int3(plGridMax - plGridMin + 1);
 
    // Local light grid.
    int3 lCell = int3(job.startCell % numberOfCells.x, (job.startCell / numberOfCells.x) % numberOfCells.y, job.startCell / (numberOfCells.x * numberOfCells.y));
    
    // Global light grid, shift by plGridMin.
    lCell += plGridMin;
    
    float3 cellWorldMin = gridPointToWorldPoint(push.lightGridExtent, push.lightCellSize, lCell, dData.cameraPos);
    float3 cellWorldMax = cellWorldMin + push.lightCellSize;
    
    float3 closest = clamp(pl.light.xyz, cellWorldMin, cellWorldMax);
    float3 d = closest - pl.light.xyz;
    bool visible = length(d) <= pl.light.w;
    
    if (!visible)
        return;
    
    uint gridOffset = gridPointToOffset(push.lightGridExtent, push.lightCellSize, lCell);
    
    lightCell cell = lightCellBuffer[push.frameIndex][gridOffset];
    
    uint prevVal = 0;
    InterlockedAdd(activeCellsBuffer[push.frameIndex][gridOffset + 5], 1, prevVal);
    
    if (prevVal + cell.nodeOffset < push.lightNodeBufferSize)
        lightCellNodeBuffer[push.frameIndex][prevVal + cell.nodeOffset].lightTypeOffset = job.lightTypeOffset;
}