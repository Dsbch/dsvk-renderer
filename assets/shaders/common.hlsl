#pragma once

#ifdef __spirv__
#define DEFINE_AS_PUSH_CONSTANT [[vk::push_constant]]
#else
#define DEFINE_AS_PUSH_CONSTANT
#endif

#define CULLING_THREAD_COUNT 128
#define MESHLET_THREAD_COUNT 32
#define TRIANGLES_PER_MESHLET 96
#define VERTICES_PER_MESHLET 64
#define VERTEX_LOOPS VERTICES_PER_MESHLET / MESHLET_THREAD_COUNT
#define TRIANGLE_LOOPS TRIANGLES_PER_MESHLET / MESHLET_THREAD_COUNT
#define MAX_LOD_LEVELS 8

static const float PI = 3.14159265359f;

#define EPSILON 0.00001f

#define MAX_UINT 4294967295
#define MAX_UINT16 0xFFFF

#define FIRST_OPAQUE_PASS_FLAG_BIT				(1 << 0)
#define SECOND_OPAQUE_PASS_FLAG_BIT				(1 << 1)
#define ACCUMILATION_PASS_FLAG_BIT              (1 << 2)
#define VOXEL_PASS_FLAG_BIT                     (1 << 4)

#define POINT_LIGHT_TYPE						(1 << 0)
#define DIRECTION_LIGHT_TYPE				    (1 << 1)

#define BLEND_ALPHA_MODE 1

#define MESH_CONTRIBUTION_PIXELS 2.0f
#define MESHLET_CONTRIBUTION_PIXELS 1.0f

// INPUT START.

struct pushConstant
{
    uint frameIndex;
    uint hzbMipLevel;
    uint mipWidth;
    uint mipHeight;
    uint cullingPassFlagBit;
    uint cmdOpaqueBufferIndex;
    uint meshCount;
    uint hzbLength;
    uint compactCapacity;
    uint directionLightsInAScene;
    uint lightCount;
    uint lightJobBufferSize;
    uint lightNodeBufferSize;
    uint lightCellSize;
    uint lightGridExtent;
};

DEFINE_AS_PUSH_CONSTANT
pushConstant push;

// DescriptorSet START.

struct skinnedVertex
{
    float3 position;
    float2 textureCoords;
    float3 normal;
    float4 tangent;
};

struct meshletBounds
{
	/* bounding sphere, useful for frustum and occlusion culling */
    float3 center;
    float radius;

	/* normal cone, useful for backface culling */
    float3 coneAxis;
    float coneCutoff; /* = cos(angle/2) */
};

// meshletAttributes and meshlet SHOULD HAVE IDENTICAL SIZE.
struct meshletAttributes
{
    uint alphaType;
    meshletBounds bounds;
};

struct meshlet
{
    uint localMaterialOffset;

    // 2 bytes index 2 bytes weight indices.
    uint indexWeightIndex;
    
    uint indexBufferOffset;
    
    // 2 bytes vertex 2 bytes triagnle indices.
    uint vertexTriangleIndex;
    
    uint vertexBufferOffset;
    uint vertexCount;
    
    uint triangleBufferOffset;
    uint triangleCount;
    
    uint weightBufferOffset;
};

struct transform
{
    float3 translation;
    float3 scale;
    float4 rotation;
};

struct perInstanceAttr
{
    transform modelTransform;
    uint globalMaterialOffset;
    uint jointIndex;
    uint jointOffset;
};

struct command
{
	// 2 bytes mesh, 2 bytes instance index.
    uint meshInstanceIndex;
    uint meshOffset;
    uint instanceOffset;
};

struct perMeshAttributes
{
    float bsRadius;
    float3 bsCenter;
	
    // First two bytes meshlet index, last two lod level count.
    uint meshletIndexLodLevelCount;
    uint meshletOffsets[8];
    float lodErrors[MAX_LOD_LEVELS];
    uint meshletEndOffset;
};

struct pointLight
{
    float3 color;
	// Position + radius.
    float4 light;
};

struct directionLight
{
    float3 color;
    float3 direction;
};

// UBO START.

struct frustum
{
    float3 worldFrontN;
    float frontDistance;
    float3 worldBackN;
    float backDistance;
    float3 worldRightN;
    float rightDistance;
    float3 worldLeftN;
    float leftDistance;
    float3 worldTopN;
    float topDistance;
    float3 worldBottomN;
    float bottomDistance;
};

struct perDrawData
{
    float4x4 debugViewProjection;
    uint useDebugCamera;
    float3 cameraFront;
    float3 cameraPos;
    float3 cameraUp;
    float4x4 view;
    float4x4 projection;
    float4x4 viewProjection;
    frustum cameraFrustum;
    float deltaTime;
    uint width;
    uint height;
    float verticalFov;
    float horizontalFov;
    float nearPlane;
    float farPlane;
    
    float4x4 prevFrameView;
    float4x4 prevFrameProjection;
    
    uint clipMapResolution;
    uint voxelSceneExtent;
    float4x4 viewVoxel;
    float4x4 projectionVoxel;
    float4x4 viewProjectionVoxel;
};

// Meshes that survived culling.
// Need that buffer to fan out meshes -> meshlets. (found that approach in Niagara renderer https://github.com/zeux/niagara).
struct meshJob
{
    uint instanceMeshletIndex;
    uint instanceOffset;
    uint firstMeshletOffset;
    // meshlets in jobs first 2 second 2 isFirstJob.
    uint meshletsInJobIsFirstPass;
};

struct meshOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    nointerpolation uint materialBase : TEXCOORD1;

    float3 worldPos : POSITIONT0;
    
    float3 normal : TANGENT0;
    float4 tangent : TANGENT1;
};

struct lightCell
{
    uint lightCount;
    uint nodeOffset;
};

struct lightCellNode
{
	// First 3 bytes is offset, last one is type.
    uint lightTypeOffset;
};

struct lightJob
{
	// First 3 bytes is offset, last one is type.
    uint lightTypeOffset;
    uint startCell;
    uint cellCount;
};

// Buffers bindigs.
// Vertex attribs.
StructuredBuffer<float4> positionBuffer[] : register(t0, space0);
StructuredBuffer<float4> normalBuffer[] : register(t1, space0);
StructuredBuffer<float4> tangenBuffer[] : register(t2, space0);
StructuredBuffer<uint4> jointIndexBuffer[] : register(t3, space0);
StructuredBuffer<float4> weightBuffer[] : register(t4, space0);

StructuredBuffer<command> commandOpaqueBuffer[] : register(t5, space0);
StructuredBuffer<command> commandAccumilationBuffer[] : register(t6, space0);

StructuredBuffer<perInstanceAttr> perInstanceBuffer[] : register(t7, space0);
StructuredBuffer<uint> vertexIndexBuffer[] : register(t8, space0);
StructuredBuffer<uint> primitiveBuffer[] : register(t9, space0);
StructuredBuffer<meshlet> meshletBuffer[] : register(t10, space0);
StructuredBuffer<meshletAttributes> meshletAttributesBuffer[] : register(t11, space0);
StructuredBuffer<float4x4> jointBuffer[] : register(t12, space0);
StructuredBuffer<perMeshAttributes> perMeshBuffer[] : register(t13, space0);
ConstantBuffer<perDrawData> drawData[] : register(b14, space0);
// First slot is:
// x = visibleCount y = groupCountX, z = groupCountY, w = groupCountZ.
RWStructuredBuffer<uint3> compactBuffer[] : register(u15, space0);
StructuredBuffer<float3> lineBuffer : register(t16, space0);
// First slot is:
// x = jobCount y = groupCountX, z = groupCountY, w = groupCountZ, and garbage uint.
RWStructuredBuffer<meshJob> jobBuffer[] : register(u17, space0);
StructuredBuffer<pointLight> pointLightsBuffer[] : register(t18, space0);
StructuredBuffer<directionLight> directionLightsBuffer[] : register(t19, space0);
RWStructuredBuffer<lightCell> lightCellBuffer[] : register(u20, space0);
RWStructuredBuffer<lightCellNode> lightCellNodeBuffer[] : register(u21, space0);
RWStructuredBuffer<uint> activeCellsBuffer[] : register(u22, space0);
RWStructuredBuffer<lightJob> lightJobBuffer[] : register(u23, space0);

// Texture bindings.
Texture2D materials[] : register(t0, space1);
SamplerState materialsSampler[] : register(s0, space1);
RWTexture3D<float4> clipMap : register(u1, space1);
Texture2D accum : register(t2, space1);
SamplerState accumSampler : register(s2, space1);
Texture2D reveal : register(t3, space1);
SamplerState revealSampler : register(s3, space1);
Texture2D<float> originalZbuffer : register(t4, space1);
RWTexture2D<float> prevFrameHzbChain[] : register(u5, space1);
RWTexture2D<float> currentFrameHzbChain[] : register(u6, space1);

float3 getPostition(uint index, uint offset)
{
    float4 pos = positionBuffer[index][offset];
    
    return pos.xyz;
}

float2 getTexCoords(uint index, uint offset)
{
    float4 pos = positionBuffer[index][offset];
    float4 normal = normalBuffer[index][offset];
    
    return float2(pos.w, normal.w);
}

float3 getNormal(uint index, uint offset)
{
    float4 normal = normalBuffer[index][offset];
    
    return normal.xyz;
}

float4 getTangent(uint index, uint offset)
{
    return tangenBuffer[index][offset];
}

uint4 getJointIndices(uint index, uint offset)
{
    return jointIndexBuffer[index][offset];
}

float4 getWieghts(uint index, uint offset)
{
    return weightBuffer[index][offset];
}

// Skins all vertex attributes if needed.
skinnedVertex skinVertex(bool isSkinned, perInstanceAttr perInst, uint index, uint offset, uint weightOffset, uint weightIndex)
{
    skinnedVertex result;
    
    result.position = getPostition(index, offset);
    result.textureCoords = getTexCoords(index, offset);
    result.normal = getNormal(index, offset);
    result.tangent = getTangent(index, offset);
    
    if (!isSkinned)
        return result;
    
    float4 weights = getWieghts(weightIndex, weightOffset);
    uint4 jointIndices = getJointIndices(weightIndex, weightOffset);

    float4x4 skin = (float4x4) 0;

    [loop]
    for (uint i = 0; i < 4; i++)
        skin += weights[i] * jointBuffer[perInst.jointIndex][perInst.jointOffset + jointIndices[i]];

    result.position = mul(skin, float4(result.position, 1.0f)).xyz;
    result.normal = normalize(mul((float3x3) skin, result.normal));
    result.tangent = float4(normalize(mul((float3x3) skin, result.tangent.xyz)), result.tangent.w);

    return result;
}

// meshopt stores the triangle offset in bytes since it stores the
// triangle indices as 3 consecutive bytes. 
//
// Since we repacked those 3 bytes to a 32-bit uint, our offset is now
// aligned to 4 and we can easily grab it as a uint without any 
// additional offset math.
uint3 unpackUint3(uint packed)
{
    uint3 result;
    
    result.x = (packed >> 0) & 0xFF;
    result.y = (packed >> 8) & 0xFF;
    result.z = (packed >> 16) & 0xFF;
    
    return result;
}

uint2 unpackUint2(uint packed)
{
    uint2 result;
    result.x = (packed >> 0) & 0xFFFF;
    result.y = (packed >> 16) & 0xFFFF;
    return result;
}

uint packUint2(uint x, uint y)
{
    return (x & 0xFFFF) | (y << 16);
}

uint2 unpackUint24Uint8(uint packed)
{
    return uint2(packed & 0xFFFFFF, packed >> 24);
}

uint packUint24Uint8(uint value, uint b)
{
    return (value & 0xFFFFFF) | ((b & 0xFF) << 24);
}

float3 rotate(float4 quat, float3 v)
{
    float3 uv = cross(quat.xyz, v);
    float3 uuv = cross(quat.xyz, uv);
    
    return v + ((uv * quat.w) + uuv) * 2.0f;
}

float3 translate(float3 translation, float3 v)
{
    return translation + v;
}

float3 scale(float3 scale, float3 v)
{
    return scale * v;
}

float3 transformPoint(transform pointTransform, float3 p)
{
    return translate(pointTransform.translation, rotate(pointTransform.rotation, scale(pointTransform.scale, p)));
}

float maxScale(float4x4 m)
{
    float3 basisX = mul(m, float4(1.0f, 0.0f, 0.0f, 0.0f)).xyz;
    float3 basisY = mul(m, float4(0.0f, 1.0f, 0.0f, 0.0f)).xyz;
    float3 basisZ = mul(m, float4(0.0f, 0.0f, 1.0f, 0.0f)).xyz;

    return max(length(basisX), max(length(basisY), length(basisZ)));
}

struct cullingData
{
    // BS pixel length.
    float pixelLength;
    // Center of a sphere for zero mip level, meaning for original image.
    float2 sphereCenterUV;
    // Closest depth, from center to camera (0, 0).
    float closestDepth;
};

struct sphereScreenExtent
{
    float3 vsCenter;
    float2 ndcCenter;
    float2 ndcBorderH;
    float2 ndcBorderV;
};

sphereScreenExtent calculateSphereScreenExtent(float4 worldSpaceSphere, float4x4 projection, float4x4 view)
{
    sphereScreenExtent result;

    // View space.
    float4 vsCenter = mul(view, float4(worldSpaceSphere.xyz, 1.0f));

    result.vsCenter = vsCenter.xyz;

    // View space tangent.
    float3 fromCamera = vsCenter.xyz - float3(0.0f, 0.0f, 0.0f);
    float fromCameraLength = length(fromCamera);

    float tangentLength = sqrt(fromCameraLength * fromCameraLength - worldSpaceSphere.w * worldSpaceSphere.w);

    float sinAlpha = tangentLength / fromCameraLength;
    float cosAlpha = worldSpaceSphere.w / fromCameraLength;

    float heightLength = sinAlpha * worldSpaceSphere.w;

    float3 uFromaCamera = normalize(fromCamera);

    float3 vsTangentH = uFromaCamera * (fromCameraLength - cosAlpha * worldSpaceSphere.w) + normalize(cross(uFromaCamera, cross(uFromaCamera, float3(1.0f, 0.0f, 0.0f)))) * heightLength;
    float3 vsTangentV = uFromaCamera * (fromCameraLength - cosAlpha * worldSpaceSphere.w) + normalize(cross(uFromaCamera, cross(uFromaCamera, float3(0.0f, 1.0f, 0.0f)))) * heightLength;

    // Clip space.
    float4 clipCenter = mul(projection, vsCenter);
    float4 clipTangentPointH = mul(projection, float4(vsTangentH, 1.0f));
    float4 clipTangentPointV = mul(projection, float4(vsTangentV, 1.0f));

    // NDC space.
    result.ndcCenter = clipCenter.xy / clipCenter.w;
    result.ndcBorderH = clipTangentPointH.xy / clipTangentPointH.w;
    result.ndcBorderV = clipTangentPointV.xy / clipTangentPointV.w;

    return result;
}

float sphereNdcRadius(float4 worldSpaceSphere, float4x4 projection, float4x4 view)
{
    sphereScreenExtent extent = calculateSphereScreenExtent(worldSpaceSphere, projection, view);

    return max(length(extent.ndcCenter - extent.ndcBorderH), length(extent.ndcCenter - extent.ndcBorderV));
}

cullingData calculateCullingData(float4 worldSpaceSphere, float4x4 projection, float4x4 view, uint width, uint height)
{
    cullingData result;

    sphereScreenExtent extent = calculateSphereScreenExtent(worldSpaceSphere, projection, view);

    float4 vsClosestToCamera = float4(extent.vsCenter.x, extent.vsCenter.y, extent.vsCenter.z + worldSpaceSphere.w, 1.0f);
    float4 clipClosestToCamera = mul(projection, vsClosestToCamera);

    result.closestDepth = clipClosestToCamera.z / clipClosestToCamera.w;

    float2 ndcNormalizedCenter = ((extent.ndcCenter + 1.0f) / 2.0f);
    float2 ndcNormalizedBorderH = ((extent.ndcBorderH + 1.0f) / 2.0f);
    float2 ndcNormalizedBorderV = ((extent.ndcBorderV + 1.0f) / 2.0f);

    float2 ndcCenterPixel = float2(ndcNormalizedCenter.x * float(width), ndcNormalizedCenter.y * float(height));
    float2 ndcBorderPixelH = float2(ndcNormalizedBorderH.x * float(width), ndcNormalizedBorderH.y * float(height));
    float2 ndcBorderPixelV = float2(ndcNormalizedBorderV.x * float(width), ndcNormalizedBorderV.y * float(height));

    float pixelLengthH = 2.0f * length(ndcCenterPixel - ndcBorderPixelH);
    float pixelLengthV = 2.0f * length(ndcCenterPixel - ndcBorderPixelV);

    result.pixelLength = max(pixelLengthH, pixelLengthV);
    result.sphereCenterUV = ndcNormalizedCenter.xy;

    return result;
}

meshletBounds worldSpaceMeshletBounds(meshletBounds bounds, transform modelTransform)
{
    meshletBounds result = bounds;
   
    result.coneAxis = normalize(rotate(modelTransform.rotation, result.coneAxis));
    
    float uniformScale = max(modelTransform.scale.x, max(modelTransform.scale.y, modelTransform.scale.z));
    
    result.center = transformPoint(modelTransform, result.center);
    result.radius *= uniformScale;
    
    return result;
}

uint meshletsInLod(perMeshAttributes attrs, uint lodLevel, uint maxLodLevel)
{
    if (lodLevel == MAX_LOD_LEVELS || lodLevel == maxLodLevel)
        return attrs.meshletEndOffset - attrs.meshletOffsets[lodLevel - 1];
    
    return attrs.meshletOffsets[lodLevel] - attrs.meshletOffsets[lodLevel - 1];
}

uint getMeshletOffset(perMeshAttributes attrs, uint lodLevel)
{
    return attrs.meshletOffsets[lodLevel - 1];
}

float4 worldSpaceBS(float4 bs, transform modelTransform)
{
    float4 result = bs;
    
    float uniformScale = max(modelTransform.scale.x, max(modelTransform.scale.y, modelTransform.scale.z));
    
    result.xyz = transformPoint(modelTransform, bs.xyz);
    result.w *= uniformScale;
    
    return result;
}

// Choose lod level based on error levels and not the distance.
// If model is far away that we can't notice errors for that lod level pick it.
// Was stolen from niagara renderer.
uint chooseLodLevel(
    perMeshAttributes meshAttr,
    perDrawData drawData,
    transform modelTransform
)
{
    float4 worldBs = worldSpaceBS(float4(meshAttr.bsCenter.xyz, meshAttr.bsRadius), modelTransform);
    uint maxLodLevels = unpackUint2(meshAttr.meshletIndexLodLevelCount).y;

    float sphereDistance = max(length(drawData.cameraPos - worldBs.xyz) - worldBs.w, 0.0f);

    // glTF uses meters, 1.0f is one meter. lodErrors are in meters, before the instance scale.

    // Height of the wall that fills the screen at sphereDistance.
    // Right triangle with one leg length = sphereDistance, angle = verticalFov / 2,
    // opposite leg = sphereDistance * tan(angle).
    // * 2.0f because two triangles, top half and bottom half of the screen.
    // visibleHeight in METERS.
    float visibleHeight = sphereDistance * 2.0f * tan(radians(drawData.verticalFov * 0.5f));

    // Meters of world space inside one pixel at sphereDistance.
    float metersInPixel = visibleHeight / float(drawData.height);

    float uniformScale = max(modelTransform.scale.x, max(modelTransform.scale.y, modelTransform.scale.z));

    // The instance scale makes errors larger, we devide to make treshold lower for larger meshes and bigger for small meshes.
    float threshold = metersInPixel / uniformScale;

    // Select first lod level.
    uint result = 1;
    
    for (uint i = 1; i < maxLodLevels; i++)
        // Example: lod error 0.02 m, threshold 0.1 m -> the error covers 1/5 of the allowed pixels, so we cannot see it.
        if (meshAttr.lodErrors[i] < threshold)
            result = i + 1;

    return result;
}

bool isTooSmall(perDrawData drawData, float4 worldBs, float pixels = 1.0f)
{
    if (dot(worldBs.xyz - drawData.cameraPos, drawData.cameraFront) - worldBs.w < drawData.nearPlane)
        return false;

    sphereScreenExtent extent = calculateSphereScreenExtent(worldBs, drawData.projection, drawData.view);

    float2 ndcNormalizedCenter = ((extent.ndcCenter + 1.0f) / 2.0f);
    float2 ndcNormalizedBorderH = ((extent.ndcBorderH + 1.0f) / 2.0f);
    float2 ndcNormalizedBorderV = ((extent.ndcBorderV + 1.0f) / 2.0f);

    float2 ndcCenterPixel = float2(ndcNormalizedCenter.x * float(drawData.width), ndcNormalizedCenter.y * float(drawData.height));
    float2 ndcBorderPixelH = float2(ndcNormalizedBorderH.x * float(drawData.width), ndcNormalizedBorderH.y * float(drawData.height));
    float2 ndcBorderPixelV = float2(ndcNormalizedBorderV.x * float(drawData.width), ndcNormalizedBorderV.y * float(drawData.height));

    float pixelLengthH = 2.0f * length(ndcCenterPixel - ndcBorderPixelH);
    float pixelLengthV = 2.0f * length(ndcCenterPixel - ndcBorderPixelV);
    
    return max(pixelLengthH, pixelLengthV) < pixels;
}

// Back face cone culling.
bool isFrontfaceMeshlet(perDrawData drawData, meshletBounds bounds)
{
    if (bounds.coneAxis.x == 0 && bounds.coneAxis.y == 0 && bounds.coneAxis.z == 0)
        return true;

    if (bounds.coneCutoff == 1.0f)
        return true;

    float3 toCenter = bounds.center - drawData.cameraPos;

    return dot(toCenter, bounds.coneAxis) < bounds.coneCutoff * length(toCenter) + bounds.radius;
}

bool isInFrustum(perDrawData drawData, meshletBounds bounds)
{
    bool front = dot(bounds.radius * drawData.cameraFrustum.worldFrontN + bounds.center, drawData.cameraFrustum.worldFrontN) - drawData.cameraFrustum.frontDistance > 0;
    bool back = dot(bounds.radius * drawData.cameraFrustum.worldBackN + bounds.center, drawData.cameraFrustum.worldBackN) - drawData.cameraFrustum.backDistance > 0;
    bool right = dot(bounds.radius * drawData.cameraFrustum.worldRightN + bounds.center, drawData.cameraFrustum.worldRightN) - drawData.cameraFrustum.rightDistance > 0;
    bool left = dot(bounds.radius * drawData.cameraFrustum.worldLeftN + bounds.center, drawData.cameraFrustum.worldLeftN) - drawData.cameraFrustum.leftDistance > 0;
    bool top = dot(bounds.radius * drawData.cameraFrustum.worldTopN + bounds.center, drawData.cameraFrustum.worldTopN) - drawData.cameraFrustum.topDistance > 0;
    bool bottom = dot(bounds.radius * drawData.cameraFrustum.worldBottomN + bounds.center, drawData.cameraFrustum.worldBottomN) - drawData.cameraFrustum.bottomDistance > 0;
    
    return front && back && right && left && top && bottom;
}

bool isInFrustum(perDrawData drawData, float4 bs)
{
    bool front = dot(bs.w * drawData.cameraFrustum.worldFrontN + bs.xyz, drawData.cameraFrustum.worldFrontN) - drawData.cameraFrustum.frontDistance > 0;
    bool back = dot(bs.w * drawData.cameraFrustum.worldBackN + bs.xyz, drawData.cameraFrustum.worldBackN) - drawData.cameraFrustum.backDistance > 0;
    bool right = dot(bs.w * drawData.cameraFrustum.worldRightN + bs.xyz, drawData.cameraFrustum.worldRightN) - drawData.cameraFrustum.rightDistance > 0;
    bool left = dot(bs.w * drawData.cameraFrustum.worldLeftN + bs.xyz, drawData.cameraFrustum.worldLeftN) - drawData.cameraFrustum.leftDistance > 0;
    bool top = dot(bs.w * drawData.cameraFrustum.worldTopN + bs.xyz, drawData.cameraFrustum.worldTopN) - drawData.cameraFrustum.topDistance > 0;
    bool bottom = dot(bs.w * drawData.cameraFrustum.worldBottomN + bs.xyz, drawData.cameraFrustum.worldBottomN) - drawData.cameraFrustum.bottomDistance > 0;
    
    return front && back && right && left && top && bottom;
}

bool isBackface(perDrawData drawData, transform modelTransform, float3 v1, float3 v2, float3 v3)
{
    v1 = transformPoint(modelTransform, v1);
    v2 = transformPoint(modelTransform, v2);
    v3 = transformPoint(modelTransform, v3);
    
    float3 normal = cross(v2 - v1, v3 - v1);
    
    float3 center = (v1 + v2 + v3) / 3;
    
    return dot(normal, drawData.cameraPos - center) < 0;
}

bool isBackface(perDrawData drawData, float3 v1, float3 v2, float3 v3)
{
    float3 normal = cross(v2 - v1, v3 - v1);
    
    float3 center = (v1 + v2 + v3) / 3;
    
    return dot(normal, drawData.cameraPos - center) < 0;
}

float3x3 calculateTBN(float4 quat, float4 tangent, float3 normal)
{
    float3 T = normalize(rotate(quat, float3(tangent.xyz)));
    float3 N = normalize(rotate(quat, normal));
    
    T = normalize(T - dot(T, N) * N);
    
    float3 B = tangent.w * cross(N, T);
    
    return transpose(float3x3(T, B, N));
}

// For smooth fallof over the radius.
float3 lightRadiance(float3 lightColor, float distance, float radius)
{
    float x = distance / radius;
    float x2 = x * x;

    float window = saturate(1.0f - x2 * x2);
    window *= window;

    float attenuation = window / max(distance * distance, 1.0f);

    return lightColor * attenuation;
}

// it's just approxiamtion the formula itself quite complex and using radiant flux that we do not have.
float3 lightRadiance(float3 lightColor, float distance)
{
    float attenuation = 1.0 / max(distance * distance, 1.0f);
    float3 radiance = mul(lightColor, attenuation);

    return radiance;
}

// baseReflectivity F0 really hard to calculate, so we use trick like that.
// for dielectrics we return approximation 0.04, for mettalic we return mix.
float3 baseReflectivity(float3 albedo, float metalic)
{
    float3 f0 = float3(0.04f, 0.04f, 0.04f); // base reflectivity of dielectrics.
    f0 = lerp(f0, albedo, metalic);

    return f0;
}

// The Fresnel equation describes the ratio of surface reflection at different surface angles.
float3 fresnelSchlick(float cosTheta, float3 f0)
{
    return f0 + (1.0 - f0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// distributionGGX - approximates the amount the surface's microfacets are aligned to the halfway vector, influenced by the roughness of the surface; this is the primary function approximating the microfacets.
float distributionGGX(float3 n, float3 h, float roughness)
{
    // not sure why we use roughness^4.
    float a = roughness * roughness;
    float a2 = a * a;
    float nDotH = max(dot(n, h), 0.0);
    float nDotH2 = nDotH * nDotH;
    
    float num = a2;
    float denom = (nDotH2 * (a2 - 1.0) + 1.0);
    float p = PI;
    denom = p * denom * denom;
    
    return num / max(denom, 0.001);
}

// geometrySchlickGGX - describes the self-shadowing property of the microfacets. When a surface is relatively rough, the surface's microfacets can overshadow other microfacets reducing the light the surface reflects.
float geometrySchlickGGX(float nDotV, float roughness)
{
    // remap roughness.
    float r = (roughness + 1.0);
    float k = (r * r) / 8.0;

    float num = nDotV;
    float denom = nDotV * (1.0 - k) + k;
    
    return num / max(denom, 0.001);
}

// geometrySmith - is used for approximation of geometrySchlickGGX.
float geometrySmith(float3 n, float3 v, float3 l, float roughness)
{
    float nDotV = max(dot(n, v), 0.0);
    float nDotL = max(dot(n, l), 0.0);
    float ggx2 = geometrySchlickGGX(nDotV, roughness);
    float ggx1 = geometrySchlickGGX(nDotL, roughness);
    
    return ggx1 * ggx2;
}

// sRGB transfer functions IEC 61966-2-1 https://en.wikipedia.org/wiki/SRGB.
float3 toRGB(float3 c)
{
    return select(c <= 0.04045f, c / 12.92f, pow((c + 0.055f) / 1.055f, 2.4f));
}

float3 toSRGB(float3 l)
{
    return select(l <= 0.0031308f, l * 12.92f, 1.055f * pow(l, 1.0f / 2.4f) - 0.055f);
}

bool hasFlag(uint mask, uint flag)
{
    return (mask & flag) != 0;
}

bool isApproximatelyEqual(float a, float b)
{
    return abs(a - b) <= (abs(a) < abs(b) ? abs(b) : abs(a)) * EPSILON;
}

int3 worldPosToVoxel(float3 worldPos, perDrawData dData)
{
    int3 result;

    worldPos += dData.voxelSceneExtent * 0.5f;
    
    result = clamp(int3(worldPos * dData.clipMapResolution / dData.voxelSceneExtent), 0, dData.clipMapResolution - 1);
    
    return result;
}

float3 pixelToRayDir(float2 pixel, perDrawData dData)
{
    float halfW = tan(radians(dData.horizontalFov * 0.5f));
    float halfH = tan(radians(dData.verticalFov * 0.5f));

    // NDC space of each pixel [-1, 1].
    float2 ndc;
    ndc.x = (pixel.x * 2.0f) / dData.width - 1.0f;
    ndc.y = 1.0f - (pixel.y * 2.0f) / dData.height;

    // Using world space front, up gives as world space dir.
    float3 fwd = normalize(dData.cameraFront);
    float3 up = normalize(dData.cameraUp);
    float3 right = cross(fwd, up);

    return normalize(right * (ndc.x * halfW) + up * (ndc.y * halfH) + fwd);
}

bool isOcluded(cullingData occData, RWTexture2D<float> hzbChain[], uint width, uint height, uint hzbLength)
{
    // Floor, because we will sample 2x2 texels for that sphere.
    uint neededChain = uint(floor(log2(max(1.0f, occData.pixelLength))));
 
    if (neededChain > hzbLength - 1)
        return false;
    
    neededChain = min(hzbLength - 1, neededChain);
                    
    // drawData.width >> neededChain => divide by 2 in power of neededChain.
    // drawData.width / 2 because zero mip starts with drawData.width / 2.
    int mipWidth = max(1, int(width / 2) >> (neededChain));
    int mipHeight = max(1, int(height / 2) >> (neededChain));

    // 2^(neededChain+1).
    float pixelsPerTexel = float(2u << neededChain);
    float2 mipTexelCoords = occData.sphereCenterUV * float2(width, height) / pixelsPerTexel - 0.5f;

    int2 topLeftTexel = clamp(int2(floor(mipTexelCoords)), int2(0, 0), int2(mipWidth - 2, mipHeight - 2));

    float d00 = hzbChain[neededChain][topLeftTexel + int2(0, 0)];
    float d10 = hzbChain[neededChain][topLeftTexel + int2(1, 0)];
    float d01 = hzbChain[neededChain][topLeftTexel + int2(0, 1)];
    float d11 = hzbChain[neededChain][topLeftTexel + int2(1, 1)];

    float minDepth = min(min(d00, d10), min(d01, d11));
                
    return !((occData.closestDepth >= minDepth) || occData.closestDepth < 0.0f);
}

bool isMeshletVisible(uint tid, meshJob job)
{
    if (hasFlag(push.cullingPassFlagBit, VOXEL_PASS_FLAG_BIT))
        return true;
    
    uint2 instanceMeshletIndex = unpackUint2(job.instanceMeshletIndex);

    meshletAttributes attrs = meshletAttributesBuffer[instanceMeshletIndex.y][job.firstMeshletOffset + tid];
    perDrawData dData = drawData[push.frameIndex];
    perInstanceAttr instanceAttr = perInstanceBuffer[instanceMeshletIndex.x][job.instanceOffset];
    meshletBounds worldBounds = worldSpaceMeshletBounds(attrs.bounds, instanceAttr.modelTransform);
    
    // Accumilation runs on entire CMD buffer, no compaction.
    if (hasFlag(push.cullingPassFlagBit, ACCUMILATION_PASS_FLAG_BIT))
    {
        cullingData occData = calculateCullingData(float4(worldBounds.center, worldBounds.radius), dData.projection, dData.view, dData.width, dData.height);
            
        return attrs.alphaType == BLEND_ALPHA_MODE && isInFrustum(dData, worldBounds) && !isTooSmall(dData, float4(worldBounds.center, worldBounds.radius), MESHLET_CONTRIBUTION_PIXELS) && !isOcluded(occData, currentFrameHzbChain, dData.width, dData.height, push.hzbLength);
    }
    
    // First opaque pass.
    if (hasFlag(push.cullingPassFlagBit, FIRST_OPAQUE_PASS_FLAG_BIT))
    {
        cullingData occData = calculateCullingData(float4(worldBounds.center, worldBounds.radius), dData.prevFrameProjection, dData.prevFrameView, dData.width, dData.height);
        
        return isFrontfaceMeshlet(dData, worldBounds) && isInFrustum(dData, worldBounds) && !isTooSmall(dData, float4(worldBounds.center, worldBounds.radius), MESHLET_CONTRIBUTION_PIXELS) && !isOcluded(occData, prevFrameHzbChain, dData.width, dData.height, push.hzbLength);
    }
    
    // Second opaque pass.
    if (hasFlag(push.cullingPassFlagBit, SECOND_OPAQUE_PASS_FLAG_BIT))
    {
        if (!isFrontfaceMeshlet(dData, worldBounds) || !isInFrustum(dData, worldBounds))
            return false;

        float4 sphere = float4(worldBounds.center, worldBounds.radius);

        if (unpackUint2(job.meshletsInJobIsFirstPass).y)
        {
            cullingData prevOcc = calculateCullingData(sphere, dData.prevFrameProjection, dData.prevFrameView, dData.width, dData.height);

            if (!isOcluded(prevOcc, prevFrameHzbChain, dData.width, dData.height, push.hzbLength))
                return false;
        }

        cullingData occData = calculateCullingData(sphere, dData.projection, dData.view, dData.width, dData.height);

        return !isTooSmall(dData, float4(worldBounds.center, worldBounds.radius), MESHLET_CONTRIBUTION_PIXELS) && !isOcluded(occData, currentFrameHzbChain, dData.width, dData.height, push.hzbLength);
    }
    
    return false;
}

float3 calculateLight(
    float3 radiance,
    float3 normal,
    float3 halfV,
    float3 view,
    float3 lightV,
    float3 albedo,
    float roughnes,
    float metalic
)
{
    // Cook-Torrance BRDF.
    float d = distributionGGX(normal, halfV, roughnes);
    float g = geometrySmith(normal, view, lightV, roughnes);
    float3 f = fresnelSchlick(max(dot(halfV, view), 0.0), baseReflectivity(albedo.rgb, metalic));

    float3 numerator = d * f * g;
    float denominator = 4.0 * max(dot(normal, view), 0.0) * max(dot(normal, lightV), 0.0) + 0.0001;
            
    // + 0.0001 to prevent divide by zero.
    float3 specular = numerator / denominator;

    // kS is equal to Fresnel
    float3 kS = f;
    
    // for energy conservation, the diffuse and specular light can't
    // be above 1.0 (unless the surface emits light); to preserve this
    // relationship the diffuse component (kD) should equal 1.0 - kS.
    float3 kD = float3(1.0f, 1.0f, 1.0f) - kS;
        
    // multiply kD by the inverse metalness such that only non-metals.
    // have diffuse lighting, or a linear blend if partly metal (pure metals have no diffuse light).
    kD *= 1.0 - metalic;

    // scale light by nDotL.
    float nDotL = max(dot(normal, lightV), 0.0f);
        
    // note that we already multiplied the BRDF by the Fresnel (kS) so we won't multiply by kS again.
    return (kD * albedo.rgb / PI + specular) * radiance * nDotL;
}

// Get translation and scale from cameraPos and cellSize.
// Grid is always AXIS ALLGINED, moves with camera.
// It's expected that grid is always bigger then world space and grid coord are int3.
int3 worldPointToGridPoint(uint gridExtent, uint cellSize, float3 p, float3 cameraPos)
{
    return int3(floor((p - cameraPos) * 1 / float(cellSize)));
}

uint gridPointToOffset(uint gridExtent, uint cellSize, int3 gridP)
{
    int cellsPerAxis = int(gridExtent / cellSize);
    int halfCellsPerAxis = cellsPerAxis / 2;
    
    gridP += halfCellsPerAxis;
    
    return uint(gridP.x + gridP.y * cellsPerAxis + gridP.z * cellsPerAxis * cellsPerAxis);
}

uint worldPointToCellOffset(uint gridExtent, uint cellSize, float3 p, float3 cameraPos)
{
    return gridPointToOffset(gridExtent, cellSize, worldPointToGridPoint(gridExtent, cellSize, p, cameraPos));
}

float3 gridPointToWorldPoint(uint gridExtent, uint cellSize, int3 gridPos, float3 cameraPos)
{
    return float3(gridPos * float(cellSize)) + cameraPos;
}

int3 gridOffsetToGridPos(uint gridOffset, uint gridExtent, uint cellSize)
{
    int cellsPerAxis = int(gridExtent / cellSize);
    
    int3 gridPos = int3(gridOffset % cellsPerAxis, (gridOffset / cellsPerAxis) % cellsPerAxis, gridOffset / (cellsPerAxis * cellsPerAxis));
    
    return gridPos - (cellsPerAxis / 2);
}

// Basicly returns MIN of AABB for the cell.
float3 gridOffsetToWorldPos(uint gridOffset, uint gridExtent, uint cellSize, float3 cameraPos)
{
    return float3((gridOffsetToGridPos(gridOffset, gridExtent, cellSize)) * float(cellSize)) + cameraPos;
}
