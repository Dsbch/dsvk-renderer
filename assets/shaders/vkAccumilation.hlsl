//  dxc -T ms_6_9 -E msmain -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshAccumilationMs.spv vkAccumilation.hlsl
//  dxc -T ps_6_9 -E psmain -spirv -fvk-use-scalar-layout -Fo vkCompiled/vkMeshAccumilationPs.spv vkAccumilation.hlsl
//  dxc -T as_6_9 -E asmain -spirv -fspv-target-env=vulkan1.3 -fvk-use-scalar-layout -fspv-extension=SPV_EXT_mesh_shader -fspv-extension=SPV_EXT_descriptor_indexing -Fo vkCompiled/vkMeshAccumilationAs.spv vkAccumilation.hlsl
//  add -fspv-debug=vulkan-with-source flag only for debug.
#include "common.hlsl"

// MS START.

[outputtopology("triangle")]
[numthreads(MESHLET_THREAD_COUNT, 1, 1)]
void msmain(
                 uint gtid : SV_GroupThreadID,
                 uint gid : SV_GroupID,
    out indices uint3 triangles[TRIANGLES_PER_MESHLET],
    out vertices meshOutput vertices[VERTICES_PER_MESHLET]
)
{
    uint3 asData = compactBuffer[push.frameIndex][gid + 1];

    uint2 instanceMeshletIndex = unpackUint2(asData.x);

    meshlet mesh = meshletBuffer[instanceMeshletIndex.y][asData.y];
    perInstanceAttr instanceAttr = perInstanceBuffer[instanceMeshletIndex.x][asData.z];
    perDrawData dData = drawData[push.frameIndex];

    uint2 indexWeightIndex = unpackUint2(mesh.indexWeightIndex);
    uint2 vertexTriangleIndex = unpackUint2(mesh.vertexTriangleIndex);

    instanceAttr.jointIndex += push.frameIndex;
    
    SetMeshOutputCounts(mesh.vertexCount, mesh.triangleCount);
    
    uint triangleID = gtid * 3;
    uint vertexID = gtid * 2;
    
    [unroll]
    for (uint i = 0; i < TRIANGLE_LOOPS; i++)
    {
        if ((triangleID + i) >= mesh.triangleCount)
            break;
        
        triangles[triangleID + i] = unpackUint3(primitiveBuffer[vertexTriangleIndex.y][mesh.triangleBufferOffset + triangleID + i]);
    }
            
    [loop]
    for (uint k = 0; k < VERTEX_LOOPS; k++)
    {
        uint idx = vertexID + k;
        
        if (idx >= mesh.vertexCount)
            break;

        uint vertexOffset = vertexIndexBuffer[indexWeightIndex.x][mesh.indexBufferOffset + idx] + mesh.vertexBufferOffset;
        uint weightOffset = vertexIndexBuffer[indexWeightIndex.x][mesh.indexBufferOffset + idx] + mesh.weightBufferOffset;

        skinnedVertex skVertex = skinVertex(indexWeightIndex.y != MAX_UINT16, instanceAttr, vertexTriangleIndex.x, vertexOffset, weightOffset, indexWeightIndex.y);
        
        float4 worldPos = float4(transformPoint(instanceAttr.modelTransform, skVertex.position), 1.0f);
        
        vertices[idx].position = mul(dData.useDebugCamera ? dData.debugViewProjection : dData.viewProjection, worldPos);
        
        vertices[idx].uv = skVertex.textureCoords;
        vertices[idx].materialBase = instanceAttr.globalMaterialOffset + mesh.localMaterialOffset * 3;
        vertices[idx].worldPos = worldPos.xyz;
        vertices[idx].normal = rotate(instanceAttr.modelTransform.rotation, skVertex.normal);
        vertices[idx].tangent = float4(rotate(instanceAttr.modelTransform.rotation, skVertex.tangent.xyz), skVertex.tangent.w);
    }
}

// MESH SHADER END.

// PIXEL SHADER END.

struct PSOutput
{
    float4 accum : SV_TARGET0;
    float4 reveal : SV_TARGET1;
};

// All calculations are made in WORLD space.
PSOutput psmain(meshOutput input)
{
    float4 albedo = materials[input.materialBase].Sample(materialsSampler[input.materialBase], input.uv);
    
    // Discard solid geometry.
    if (albedo.a >= 0.99f)
        discard;
 
    perDrawData dData = drawData[push.frameIndex];
    
    // Model rotation is already baked into tangent and normal.
    float3x3 TBN = calculateTBN(float4(0, 0, 0, 1), input.tangent, input.normal);
    
    float4 metalicRoughnes = materials[input.materialBase + 2].Sample(materialsSampler[input.materialBase + 2], input.uv);
    float4 normalTexture = materials[input.materialBase + 1].Sample(materialsSampler[input.materialBase + 1], input.uv);
    float3 normal = normalTexture.rgb * 2.0f - 1.0f;
    float metalic = metalicRoughnes.b;
    float roughnes = metalicRoughnes.g;
    
    normal = normalize(normal);
    
    // Normal from tangent space -> world space.
    normal = mul(TBN, normal);
    
    albedo = float4(albedo.rgb, albedo.a);
    
    // render equation.
    float3 V = normalize(dData.cameraPos - input.worldPos);
    float3 l0 = float3(0.0f, 0.0f, 0.0f);
    
    // Direction lights are always used for each pixel light calculation.
    [loop]
    for (int i = 0; i < push.directionLightsInAScene; ++i)
    {
        directionLight dl = directionLightsBuffer[push.frameIndex][i];
        
        float3 lightV = normalize(-dl.direction);
        float3 halfV = normalize(lightV + V);
    
            // For direct light only.
        float3 radiance = dl.color;
        
        l0 += calculateLight(radiance, normal, halfV, V, lightV, albedo.xyz, roughnes, metalic);
    }
    
    // Point lights.
    int3 cellPos = worldPointToGridPoint(push.lightGridExtent, push.lightCellSize, input.worldPos, dData.cameraPos);
    int halfCellsPerAxis = push.lightGridExtent / push.lightCellSize / 2;

    lightCell cell = (lightCell) 0;
    if (all(cellPos >= -halfCellsPerAxis) && all(cellPos < halfCellsPerAxis))
        cell = lightCellBuffer[push.frameIndex][worldPointToCellOffset(push.lightGridExtent, push.lightCellSize, input.worldPos, dData.cameraPos)];
       
    [loop]
    for (int i = 0; i < cell.lightCount; ++i)
    {
        pointLight pl = pointLightsBuffer[push.frameIndex][unpackUint24Uint8(lightCellNodeBuffer[push.frameIndex][cell.nodeOffset + i].lightTypeOffset).x];
        
        float3 lightPos = pl.light.xyz;
        float3 lightColor = pl.color;

        float3 lightV = normalize(pl.light.xyz - input.worldPos);
        float3 halfV = normalize(lightV + V);
    
            // radiance per per light source.
        float3 radiance = lightRadiance(lightColor, length(lightPos - input.worldPos), pl.light.w);

        l0 += calculateLight(radiance, normal, halfV, V, lightV, albedo.xyz, roughnes, metalic);
    }

    // Add simple ambient lighting (constant 0.03 should be replaced with IBL or VCT)
    float3 ambient = float3(0.03, 0.03, 0.03) * albedo.rgb * normalTexture.a;
    
    float3 color = ambient + l0;

    // HDR tonemapping
    color = color / (color + float3(1.0f, 1.0f, 1.0f));
    
    color = toSRGB(color);
    
    float alpha = albedo.a;
    
    float weight = clamp(pow(min(1.0f, alpha * 10.0f) + 0.01f, 3.0f) * 1e8f *
                   pow(1.0f - input.position.z * 0.9f, 3.0f), 1e-2f, 3e3f);
    
    PSOutput output;
    output.accum = float4(color.rgb * alpha, alpha) * weight;
    output.reveal = float4(alpha, 0.0f, 0.0f, 1.0f);
    
    return output;
}

// PIXEL SHADER END.
