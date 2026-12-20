//  dxc -T cs_6_9 -E main -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkCellNodeInitialization.spv vkCellNodeInitialization.hlsl
//  add -fspv-debug=vulkan-with-source flag only for debug.
#include "common.hlsl"

[numthreads(CULLING_THREAD_COUNT, 1, 1)]
void main(
    uint gid : SV_GroupID,
    uint gtid : SV_GroupThreadID,
    uint dtid : SV_DispatchThreadID
)
{
    if (dtid >= activeCellsBuffer[push.frameIndex][3])
        return;
    
    lightCell cell = lightCellBuffer[push.frameIndex][activeCellsBuffer[push.frameIndex][dtid + 5]];

    uint laneSlot = WavePrefixSum(cell.lightCount);
    uint waveSlots = WaveActiveSum(cell.lightCount);
    
    uint groupBase = 0;
    if (WaveIsFirstLane())
        InterlockedAdd(activeCellsBuffer[push.frameIndex][4], waveSlots, groupBase);
    
    groupBase = WaveReadLaneFirst(groupBase);
        
    if (groupBase + laneSlot + cell.lightCount > push.lightNodeBufferSize)
        lightCellBuffer[push.frameIndex][activeCellsBuffer[push.frameIndex][dtid + 5]].lightCount = 0;
        
    lightCellBuffer[push.frameIndex][activeCellsBuffer[push.frameIndex][dtid + 5]].nodeOffset = groupBase + laneSlot;
}