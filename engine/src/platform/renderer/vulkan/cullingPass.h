#pragma once

#include <pch.h>

#include "resourceManager.h"
#include "base/include.h"

namespace engine
{
	// Culling of geometry + lights.
	// All pipelines and compute calls for culling here .
	struct cullingPass
	{
	public:
		error init(std::shared_ptr<context> ctx, std::shared_ptr<vulkanContext> vulkanContext, std::shared_ptr<resourceManager> resourceManager);
		error destroy();

		error buildHZB(VkCommandBuffer cmd, renderer::renderParams in, uint32_t frameIndex);

		struct cullMeshletsParams
		{
			uint32_t cullStage;
			uint32_t opaqueCmdBufferIndex;
			uint32_t hzbLength;
			uint32_t meshCount;
			uint32_t compactCapacity;
			vulkanBuffer dispatchBuffer;
		};
		  
		error cullMeshes(VkCommandBuffer cmd, renderer::renderParams in, cullMeshletsParams params, uint32_t frameIndex);
		error cullMeshlets(VkCommandBuffer cmd, renderer::renderParams in, cullMeshletsParams params, uint32_t frameIndex);
	
		struct cullLightsParams
		{
			// For now just light count.
			// Later will use counter for each type of light.
			uint32_t lightCount;
			uint32_t lightJobBufferSize; 
			uint32_t lightNodeBufferSize;
			uint32_t lightCellSize;
			uint32_t lightGridExtent;
		};

		error cullLights(VkCommandBuffer cmd, renderer::renderParams in, cullLightsParams params, uint32_t frameIndex);
	private:
		std::shared_ptr<context> mCtx;
		std::shared_ptr<resourceManager> mResourceManager;
		std::shared_ptr<vulkanContext> mVulkanCtx;

		// Geometry culling pipelines.
		computePipeline mBuildHzbPipeline;
		computePipeline mCullingMeshPipeline;
		computePipeline mCullingMeshletPipeline;

		// Ligth culling pipelines.
		computePipeline mLightJobGenerationPipeline;
		computePipeline mCompactActiveCellsPipeline;
		computePipeline mNodeInitializationPipeline;
		computePipeline mNodeFillPipeline;

		error initComputePipeline();
	};
}