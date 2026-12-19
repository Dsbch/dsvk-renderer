#pragma once

#include <pch.h>

#include "base/include.h"

namespace engine
{
	struct resourceManager
	{
	public:
		resourceManager() = default;
		resourceManager(const resourceManager&) = delete;

		void init(std::shared_ptr<context> ctx, std::shared_ptr<vulkanContext> vulkanCtx);
		error build(uint32_t width, uint32_t height);
		void destroy();
		
		std::pair<VkDescriptorSet, VkDescriptorSetLayout> getBufferDescriptorSet() const;
		std::pair<VkDescriptorSet, VkDescriptorSetLayout> getTextureDescriptorSet() const;
		VkSampler getSampler() const;

		// Should be called each frame before render.
		// Will update descriptors for all managed resources.
		error updateDescriptors(uint32_t frameIndex);
		
		// For models.
		error addToRender(const model& m, uint32_t frameIndex);
		error updateInstance(const model& m, uint32_t frameIndex);
		error updateAnimations(const UID uid, const std::vector<glm::mat4>& toUpd, uint32_t frameIndex);
		void removeFromRender(const model& m, uint32_t frameIndex);

		// For lights.
		error addLight(const light& l, uint32_t frameIndex);
		error updateLight(const light& l, uint32_t frameIndex);
		error removeLight(const light& l, uint32_t frameIndex);

		error changeViewPort(uint32_t width, uint32_t height);

		error addLine(line l);
		error updatePerDrawBuffer(perDrawData data, uint32_t frameIndex);
	
		void bindDescriptorSets(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint, VkPipelineLayout layout);

		void transitionColorAttachmentImage(
			VkCommandBuffer cmd,
			VkImageLayout current,
			VkImageLayout newLayout,
			VkPipelineStageFlags2 srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
			VkPipelineStageFlags2 dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT
		) const;
		void transitionDepthImage(
			VkCommandBuffer cmd,
			VkImageLayout current,
			VkImageLayout newLayout,
			VkPipelineStageFlags2 srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
			VkPipelineStageFlags2 dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT
		) const;
		void transitionAccumImage(
			VkCommandBuffer cmd,
			VkImageLayout current,
			VkImageLayout newLayout,
			VkPipelineStageFlags2 srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
			VkPipelineStageFlags2 dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT
		) const;
		void transitionRevealImage(
			VkCommandBuffer cmd,
			VkImageLayout current,
			VkImageLayout newLayout,
			VkPipelineStageFlags2 srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
			VkPipelineStageFlags2 dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT
		) const;
		void transitionCurrentFrameHzbChainImages(
			VkCommandBuffer cmd,
			VkImageLayout current,
			VkImageLayout newLayout,
			VkPipelineStageFlags2 srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
			VkPipelineStageFlags2 dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT
		) const;
		void transitionPrevFrameHzbChainImages(
			VkCommandBuffer cmd,
			VkImageLayout current,
			VkImageLayout newLayout,
			VkPipelineStageFlags2 srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
			VkPipelineStageFlags2 dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
			VkAccessFlags2 dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT | VK_ACCESS_2_MEMORY_READ_BIT
		) const;

		vulkanImage getColorAttachmentImage(bool needResolve) const;
		vulkanImage getDepthImage(bool needResolve) const;
		vulkanImage getAccumImage(bool needResolve) const;
		vulkanImage getRevealImage(bool needResolve) const;
		vulkanImage getClipMap() const;
		std::span<vulkanImage> getPrevFrameHZB();
		std::span<vulkanImage> getCurrentFrameHZB();
		const std::map<UID, commandBuffer>& getOpaqueCmdBuffers() const;
		const commandBuffer* getOpaqueCmdBuffer(UID pixelShaderID) const;
		const commandBuffer& getAccumilationCmdBuffer() const;
		const vulkanBuffer& getCompactBuffer(uint32_t frameIndex) const;
		const vulkanBuffer& getMeshletJobBuffer(uint32_t frameIndex) const;
		const vulkanBuffer& getLightJobBuffer(uint32_t frameIndex) const;
		const vulkanBuffer& getLightCellNodeBuffer(uint32_t frameIndex) const;
		const vulkanBuffer& getActiveLightCellsBuffer(uint32_t frameIndex) const;
		const vulkanBuffer& getLightCellBuffer(uint32_t frameIndex) const;
		const vulkanBuffer& getLinebuffer() const;
		const uint32_t getCompactCapacity() const;
		void copyCurrentHzbToPrev(VkCommandBuffer cmd) const;
		const uint32_t getPointLightCount(uint32_t frameIndex) const;
		const uint32_t getDirectionLightCount(uint32_t frameIndex) const;
	private:
		void destroyViewPortDependantResources();
		error buildResources(uint32_t width, uint32_t height);
		error buildViewPortDependantResources(uint32_t width, uint32_t height);
		error buildDescriptors();
		void updateWriteAfterViewPortChange();

		uint32_t getMaxCmdBufferSize(uint32_t frameIndex) const;
		uint32_t getMaxJobCount(uint32_t frameIndex) const;

		// Control fields.
		std::shared_ptr<context> mCtx;
		std::shared_ptr<vulkanContext> mVulkanCtx;
		
		struct descriptorsBindings
		{
			uint32_t storageBufferBindings = 23;
			uint32_t uniformBufferBindings = 1;
			
			uint32_t storageImageBindings = 3;
			uint32_t combinedSampledImageBindings = 4;

			// Buffers bindings.
			uint32_t positionsBinding = 0;
			uint32_t normalBinding = 1;
			uint32_t tangentBinding = 2;
			uint32_t jointIndexBinding = 3;
			uint32_t weightBinding = 4;
			uint32_t cmdOpaqueBufferBinding = 5;
			uint32_t cmdAccumilationBufferBinding = 6;
			uint32_t perInstanceBinding = 7;
			uint32_t indexBinding = 8;
			uint32_t primitiveBinding = 9;
			uint32_t meshletBinding = 10;
			uint32_t meshletAttributesBinding = 11;
			uint32_t jointsBinding = 12;
			uint32_t perMeshBinding = 13;
			uint32_t perDrawBufferUboBinding = 14;
			uint32_t compactBufferBinding = 15;
			uint32_t lineBufferBinding = 16;
			uint32_t meshletJobBufferBinding = 17;
			uint32_t pointLightBufferBinding = 18;
			uint32_t directionLightBufferBinding = 19;
			uint32_t cellBufferBinding = 20;
			uint32_t lightCellNodeBufferBinding = 21;
			uint32_t activeCellsBufferBinding = 22;
			uint32_t lightJobBufferBinding = 23;

			// Texture bindings.
			uint32_t materialArrayBinding = 0;
			uint32_t clipMapBinding = 1;
			uint32_t accumBinding = 2;
			uint32_t revealBinding = 3;
			uint32_t orignalZBufferBinding = 4;
			uint32_t prevFrameHzbBinding = 5;
			uint32_t currentFrameHzbBinding = 6;
		};

		descriptorsBindings mBindings;
		descriptorSet mBufferDescriptorSet;
		descriptorSet mTextureDescriptorSet;

		// Managed resources.
		VkSampler mSampler;

		// Buffers.
		commandBuffer mAccumilationCommandBuffer;
		std::map<UID, commandBuffer> mOpaqueCommandBuffers;
		bufferRegistry mPositionRegistry;
		bufferRegistry mNormalRegistry;
		bufferRegistry mTangentRegistry;
		bufferRegistry mJointIndexRegistry;
		bufferRegistry mWeightRegistry;
		bufferRegistry mIndexRegistry;
		bufferRegistry mPrimitiveRegistry;
		bufferRegistry mMeshletRegistry;
		bufferRegistry mMeshletAttributesRegistry;
		bufferRegistry mPerMeshRegistry;
		bufferRegistry mPerInstanceRegistry;
		bufferRegistry mJointRegistry;
		vulkanBuffer mLineBuffer;
		std::vector<vulkanBuffer> mUboPerDrawBuffer;
		std::vector<vulkanBuffer> mMeshletJobBuffer;
		uint32_t mCompactCapacity;
		std::vector<vulkanBuffer> mCompactBuffer;
		sequentialBuffer mPointLightBuffer;
		sequentialBuffer mDirectionLightBuffer;
		std::vector<vulkanBuffer> mCellBuffer;
		std::vector<vulkanBuffer> mLightCellNodeBuffer;
		std::vector<vulkanBuffer> mActiveCellsBuffer;
		std::vector<vulkanBuffer> mLightJobBuffer;

		// Texture buffers.
		materialRegistry mMaterialRegistry;
		vulkanImage mClipMap;
		vulkanImage mAccumImage;
		vulkanImage mRevealImage;
		vulkanImage mAccumResolveImage;
		vulkanImage mRevealResolveImage;
		vulkanImage mColorAttachmentImage;
		vulkanImage mColorAttachmentResolveImage;
		vulkanImage mDepthImage;
		vulkanImage mDepthResolveImage;
		std::vector<vulkanImage> mPrevFrameHZB;
		std::vector<vulkanImage> mCurrentFrameHZB;
	};
}