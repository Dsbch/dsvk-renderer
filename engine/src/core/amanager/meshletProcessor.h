#pragma once

#include <pch.h>
#include "platform/renderer/vertex.h"
#include "primitiveProcessor.h"

struct cgltf_data;

namespace engine
{
	std::vector<glm::vec4> calculateTangents(
		const std::vector<glm::vec4>& positions,
		const std::vector<glm::vec4>& normals,
		const std::vector<uint32_t>& indices
	);

	std::vector<uint32_t> repackPrimitives(
		const std::vector<uint8_t>& primitives,
		std::vector<meshletData>& meshlets
	);

	std::pair<glm::vec3, float> calculateBoundingSphere(const std::vector<glm::vec3>& positions);
	std::pair<glm::vec3, float> calculateBoundingSphere(const std::vector<glm::vec4>& positions);

	error remapMesh(primitive& prim, bool isSkinned);

	inline constexpr uint32_t errCodeEmptyLod = 1;

	error generateMeshlets(
		std::span<const glm::vec4> positions,
		std::span<const glm::vec4> normals,
		std::span<const uint32_t> indicies,
		std::vector<meshletData>& mOut,
		std::vector<uint8_t>& pOut,
		std::vector<uint32_t>& iOut,
		size_t maxVert, size_t maxTriangles, float coneWieght,
		float errorLevel,
		size_t targetIndexCount,
		uint32_t materialOffset,
		alphaModeType alphaType,
		float* resultError = nullptr
	);

	error generateLodLevel(
		std::span<const glm::vec4> positions,
		std::span<const glm::vec4> normals,
		std::span<const uint32_t> i,
		std::vector<meshletData>& meshletsOut,
		std::vector<uint32_t>& indicesOut,
		std::vector<uint32_t>& repackedPrimitivesOut,
		size_t targetIndexCount,
		size_t maxVert,
		size_t maxTriangles,
		float coneWeight,
		float errorLevel,
		uint32_t materialOffset,
		alphaModeType alphaMode,
		float* resultError = nullptr
	);

	withError<std::pair<std::vector<mesh>, std::vector<perMeshAttributes>>> proccessMeshes(const cgltf_data* data, size_t maxTriangles, size_t maxVert,float coneWeight, float errorLevel);
	
	struct proccessedAnimation
	{
		std::shared_ptr<std::vector<skin>> skinData;
		std::shared_ptr<std::vector<joint>> jointData;
		std::shared_ptr<std::vector<uint32_t>> jointOrder;
		std::shared_ptr<std::vector<animation>> animationData;
	};
	proccessedAnimation proccessAnimations(const cgltf_data* data);

	// Need to calculate conservative meshlet bounds and cones for animated meshes.
	void recalculateMeshletBounds(
		mesh& m, 
		perMeshAttributes& attrs, 
		animationAsset animAsset
	);
}