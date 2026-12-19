#pragma once

#include <pch.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/mat3x3.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtx/matrix_decompose.hpp>

#include "shader.h"
#include "texture.h"

// Below are only GPU buffers layouts and push constants.
namespace engine
{
#define FIRST_OPAQUE_PASS_FLAG_BIT				(1 << 0)
#define SECOND_OPAQUE_PASS_FLAG_BIT				(1 << 1)
#define ACCUMILATION_PASS_FLAG_BIT              (1 << 2)
#define VOXEL_PASS_FLAG_BIT						(1 << 4)
#define MAX_LOD_LEVELS 8
#define POINT_LIGHT_TYPE						(1 << 0)
#define DIRECTION_LIGHT_TYPE				    (1 << 1)

	struct transform
	{
		glm::vec3 translation;
		glm::vec3 scale;
		glm::quat rotation;
	};

	struct perInstanceAttr
	{
		// Per instance transform + materials.
		transform modelTransform;
		uint32_t globalMaterialOffset;
		// Per instance animation.
		uint32_t jointIndex;
		uint32_t jointOffset;
	};

	struct meshletBounds
	{
		/* bounding sphere, useful for frustum and occlusion culling */
		glm::vec3 center;
		float radius;
		/* normal cone, useful for backface culling */
		glm::vec3 coneAxis;
		float coneCutoff; /* = cos(angle/2) */
	};

	struct meshletAttributes
	{
		uint32_t alphaType;
		meshletBounds bounds;
	};

	struct meshlet
	{
		uint32_t localMaterialOffset;

		// 2 bytes index 2 bytes weight indices.
		uint32_t indexWeightIndex;

		uint32_t indexBufferOffset;

		// 2 bytes vertex 2 bytes triagnle indices.
		uint32_t vertexTriangleIndex;

		uint32_t vertexBufferOffset;
		uint32_t vertexCount;

		uint32_t triangleBufferOffset;
		uint32_t triangleCount;

		uint32_t weightBufferOffset;
	};

	// Connects meshes with instance attributes.
	struct meshShaderCMD
	{
		// 2 bytes meshlet, 2 bytes instance index.
		uint32_t meshInstanceIndex;

		uint32_t meshOffset;
		uint32_t instanceOffset;
	};

	struct perMeshAttributes
	{
		float	  bsRadius;
		glm::vec3 bsCenter;

		// First two bytes meshlet index, last two lod level count.
		uint32_t meshletIndexLodLevelCount;
		uint32_t meshletOffsets[MAX_LOD_LEVELS];
		float lodErrors[MAX_LOD_LEVELS];
		uint32_t meshletEndOffset;
	};

	struct frustum
	{
		glm::vec3 worldFrontN;
		float frontDistance;
		glm::vec3 worldBackN;
		float backDistance;
		glm::vec3 worldRightN;
		float rightDistance;
		glm::vec3 worldLeftN;
		float leftDistance;
		glm::vec3 worldTopN;
		float topDistance;
		glm::vec3 worldBottomN;
		float bottomDistance;
	};

	struct voxelDrawParams
	{
		uint32_t clipMapResolution;
		uint32_t voxelSceneExtent;
		glm::mat4 viewVoxel;
		glm::mat4 projectionVoxel;
		glm::mat4 viewProjectionVoxel;
	};

	struct perDrawData
	{
		glm::mat4 debugViewProjection;

		uint32_t useDebugCamera;

		glm::vec3 cameraFront;
		glm::vec3 cameraPos;
		glm::vec3 cameraUp;
		glm::mat4 view;

		glm::mat4 projection;
		glm::mat4 viewProjection;

		frustum cameraFrustum;
		float deltaTime;

		uint32_t width;
		uint32_t height;

		float verticalFov;
		float horizontalFov;
		float nearPlane;
		float farPlane;

		glm::mat4 prevFrameView;
		glm::mat4 prevFrameProjection;

		voxelDrawParams voxelParams;
	};

	struct pushConstants
	{
		uint32_t frameIndex;
		uint32_t hzbMipLevel;
		uint32_t mipWidth;
		uint32_t mipHeight;
		uint32_t cullingPassFlagBit;
		uint32_t cmdOpaqueBufferIndex;
		uint32_t meshCount;
		uint32_t hzbLength;
		uint32_t compactCapacity;
	
		uint32_t directionLightsInAScene;

		uint32_t lightCount;
		uint32_t lightJobBufferSize;
		uint32_t lightNodeBufferSize;
		uint32_t lightCellSize;
		uint32_t lightGridExtent;
	};

	// Meshes that survived culling.
	// Need that buffer to fan out meshes -> meshlets. (found that approach in Niagara renderer https://github.com/zeux/niagara).
	struct meshJob
	{
		uint32_t instanceMeshletIndex;
		uint32_t instanceOffset;
		uint32_t firstMeshletOffset;
		// meshlets in jobs first 2 second 2 isFirstJob.
		uint32_t meshletsInJobIsFirstPass;
	};

	struct line
	{
		glm::vec3 p1;
		glm::vec3 p2;
	};

	struct pointLight
	{
		glm::vec3 color;
		// Position + radius.
		glm::vec4 light;
	};

	struct directionLight
	{
		glm::vec3 color;
		glm::vec3 direction;
	};

	struct lightCell
	{
		uint32_t lightCount;
		uint32_t nodeOffset;
	};

	struct lightCellNode
	{
		// First 3 bytes is offset, last one is type.
		uint32_t lightTypeOffset;
	};

	struct lightJob
	{
		// First 3 bytes is offset, last one is type.
		uint32_t lightTypeOffset;
		uint32_t startCell;
		uint32_t cellCount;
	};
}

static_assert(std::is_trivially_constructible_v<engine::lightCell>&& std::is_standard_layout_v<engine::lightCell>);
static_assert(std::is_trivially_constructible_v<engine::lightCellNode>&& std::is_standard_layout_v<engine::lightCellNode>);
static_assert(std::is_trivially_constructible_v<engine::directionLight> && std::is_standard_layout_v<engine::directionLight>);
static_assert(std::is_trivially_constructible_v<engine::pointLight> && std::is_standard_layout_v<engine::pointLight>);
static_assert(std::is_trivially_constructible_v<engine::perInstanceAttr> && std::is_standard_layout_v<engine::perInstanceAttr>);
static_assert(std::is_trivially_constructible_v<engine::transform> && std::is_standard_layout_v<engine::transform>);
static_assert(std::is_trivially_constructible_v<engine::meshShaderCMD> && std::is_standard_layout_v<engine::meshShaderCMD>);
static_assert(std::is_trivially_constructible_v<engine::meshlet> && std::is_standard_layout_v<engine::meshlet>);
static_assert(std::is_trivially_constructible_v<engine::meshletBounds> && std::is_standard_layout_v<engine::meshletBounds>);
static_assert(std::is_trivially_constructible_v<engine::perMeshAttributes> && std::is_standard_layout_v<engine::perMeshAttributes>);
static_assert(std::is_trivially_constructible_v<engine::pointLight> && std::is_standard_layout_v<engine::pointLight>);
static_assert(sizeof(engine::meshlet) == sizeof(engine::meshletAttributes));

// Below are structs that renderer operates with.
namespace engine
{
	bool hasFlag(uint32_t mask, uint32_t flag);

	glm::mat4 toMat4(const transform& trs);

	struct aabb
	{
		glm::vec3 min;
		glm::vec3 max;
	};

	uint32_t packUint16Uint16(uint32_t x, uint32_t y);

	template<class T>
	struct dataWithLodLevels
	{
		float lodErrors[MAX_LOD_LEVELS];
		uint32_t lodOffsets[MAX_LOD_LEVELS];
		std::vector<T> data;

		uint32_t getFirstLodLevelCount() const;
	};

	struct meshletData
	{
		meshlet m;
		meshletAttributes attributes;
	};

	struct mesh
	{
		// Vertex attributes.
		// In pos fourth parameter is X texCoord.
		std::vector<glm::vec4> positions;
		// In normal fourth parameter is Y texCoord.
		std::vector<glm::vec4> normal;
		std::vector<glm::vec4> tangent;
		std::vector<glm::uvec4> jointIndices;
		std::vector<glm::vec4> weights;

		// Meshlets data.
		dataWithLodLevels<uint32_t> indices;
		dataWithLodLevels<uint32_t> primitives;
		dataWithLodLevels<meshletData> meshlets;

		mutable UID hashVal = 0;

		UID hash() const;
	};

	enum class alphaModeType
	{
		opaque,
		blend,
		mask,
	};

	struct materialTextures
	{
		std::shared_ptr<const texture> albedo;
		std::shared_ptr<const texture> normal;
		std::shared_ptr<const texture> metallicRoughness;
		alphaModeType alphaMode;
	};

	struct materials
	{
		std::shared_ptr<const shader> pixelShader;
		std::vector<materialTextures> textures;

		mutable UID hashVal = 0;

		UID hash() const;

		bool hasBlendMaterials() const;
	};

	struct joint
	{
		// Only local transform here, we do not store current state for each animation.
		transform restPose;
		int parentIdx; // -1 for the root.
	};

	struct skin
	{
		// Indeces to a global NODE (gltf stuff) array, ALL nodes for the MODEL.
		std::vector<uint32_t> skinJoints;
		// Inverse bind matrices for each joint in the skin.
		std::vector<glm::mat4> inverseBinds;
		// Calculate final joint matrices after all animations were run and blended.
		void calculateJointMatrices(const std::vector<glm::mat4>& world, std::vector<glm::mat4>& out, uint32_t writeOffset) const;
	};

	enum class animationType
	{
		tr,
		rt,
		sc,
	};

	enum class interpolationType
	{
		linear,
		cubicspline,
		step,
	};

	struct channel
	{
		animationType aType;
		interpolationType iType;

		// Index to a global NODE (gltf stuff) array, ALL nodes for the MODEL.
		// Skin joints should be build from skin joints array.
		uint32_t jointIndex;

		std::shared_ptr<const std::vector<float>> timestamps;
		std::shared_ptr<const std::vector<transform>> keyframes;
	};

	struct animation
	{
		std::string name;
		// Total animation duration.
		float duration;
		std::vector<channel> channels;

		// Here t is animation sample time. Pose is a copy of a perIsntance joint array.
		// After the call pose will hold final posses for each joint for that animation.
		void sample(float t, std::vector<transform>& pose) const;
	};

	struct animationAsset
	{
		std::shared_ptr<const std::vector<skin>> skinData;
		std::shared_ptr<const std::vector<joint>> jointData;
		std::shared_ptr<const std::vector<uint32_t>> jointOrder;
		std::shared_ptr<const std::vector<animation>> animationData;
	};

	struct animationState
	{
		uint32_t animationIndex;
		float    time;
		float    weight;
	};

	struct model
	{
		UID id;
		perInstanceAttr instanceAttributes;
		std::shared_ptr<const std::vector<mesh>> meshData;
		std::shared_ptr<const std::vector<perMeshAttributes>> perMeshData;
		materials mat;

		animationAsset animAsset;

		bool operator<(const model& other) const
		{
			return id < other.id;
		}

		aabb calculateWorldSpaceAABB() const;
	};

	template<class T>
	inline uint32_t dataWithLodLevels<T>::getFirstLodLevelCount() const
	{
		if (lodOffsets[1] != std::numeric_limits<uint32_t>::max())
			return lodOffsets[1];

		return uint32_t(data.size());
	}

	enum class lightType
	{
		point, direction
	};

	struct light
	{
		UID id;
		lightType type;
		glm::vec3 color;
		glm::vec3 direction;

		glm::vec4 pointLight;

		bool operator<(const light& other) const
		{
			return id < other.id;
		}
	};

	void playActiveAnimations(
		float deltaTime,
		animationAsset animAsset,
		std::vector<animationState>& states,
		std::vector<glm::mat4>& out
	);
}
