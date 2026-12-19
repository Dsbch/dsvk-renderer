#include <pch.h>
#include "resourceManager.h"

namespace engine
{
	void resourceManager::init(std::shared_ptr<context> ctx, std::shared_ptr<vulkanContext> vulkanCtx)
	{
		mCtx = ctx;
		mVulkanCtx = vulkanCtx;

		mCompactCapacity = 2 << 25;
	}

	error resourceManager::build(uint32_t width, uint32_t height)
	{
		error err = buildResources(width, height);
		if (err)
			return err;

		err = buildDescriptors();
		if (err)
			return err;

		return {};
	}

	void resourceManager::destroy()
	{
		destroyViewPortDependantResources();
	}

	std::pair<VkDescriptorSet, VkDescriptorSetLayout> resourceManager::getBufferDescriptorSet() const
	{
		return mBufferDescriptorSet.getDescriptorSet();
	}

	std::pair<VkDescriptorSet, VkDescriptorSetLayout> resourceManager::getTextureDescriptorSet() const
	{
		return mTextureDescriptorSet.getDescriptorSet();
	}

	VkSampler resourceManager::getSampler() const
	{
		return mSampler;
	}

	error resourceManager::updateDescriptors(uint32_t frameIndex)
	{
		if (mLineBuffer.needDescriptorUpdate())
		{
			std::vector<VkDescriptorBufferInfo> bufferInfo{
				VkDescriptorBufferInfo{.buffer = mLineBuffer.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE}
			};

			auto writeInfo = descriptorSet::getWriteInfo(mBindings.lineBufferBinding, bufferInfo);
			mBufferDescriptorSet.updateWrite(writeInfo);

			mLineBuffer.setUpdated();
		}

		// Update command buffer for mesh pipeline.
		for (auto& [_, p] : mOpaqueCommandBuffers)
		{
			error err = p.updateCommandBuffer(
				commandBuffer::updateCommandBufferParams{
					.device = mVulkanCtx->device,
					.allocator = mVulkanCtx->allocator,
					.is = mVulkanCtx->iSubmit,
					.frameIndex = frameIndex,
				}
				);
			if (err)
				return err;
		}

		error err = mAccumilationCommandBuffer.updateCommandBuffer(
			commandBuffer::updateCommandBufferParams{
				.device = mVulkanCtx->device,
				.allocator = mVulkanCtx->allocator,
				.is = mVulkanCtx->iSubmit,
				.frameIndex = frameIndex,
			}
			);
		if (err)
			return err;

		bool needUpdate = false;

		for (auto& [_, p] : mOpaqueCommandBuffers)
			needUpdate |= p.needDescriptorUpdate();

		// update cmd opaque buffer.
		if (needUpdate)
		{
			std::vector<VkDescriptorBufferInfo> cmdBuffersInfo{};

			for (auto& [_, p] : mOpaqueCommandBuffers)
			{
				auto info = p.getBufferInfo();
				cmdBuffersInfo.insert(cmdBuffersInfo.end(), info.begin(), info.end());
			}

			auto cmdWriteInfo = descriptorSet::getWriteInfo(mBindings.cmdOpaqueBufferBinding, cmdBuffersInfo);

			mBufferDescriptorSet.updateWrite(cmdWriteInfo);

			for (auto& [_, p] : mOpaqueCommandBuffers)
				p.setUpdated();
		}

		// update cmd accumilation buffer.
		if (mAccumilationCommandBuffer.needDescriptorUpdate())
		{
			std::vector<VkDescriptorBufferInfo> cmdBuffersInfo{};

			auto info = mAccumilationCommandBuffer.getBufferInfo();
			cmdBuffersInfo.insert(cmdBuffersInfo.end(), info.begin(), info.end());

			auto cmdWriteInfo = descriptorSet::getWriteInfo(mBindings.cmdAccumilationBufferBinding, cmdBuffersInfo);

			mBufferDescriptorSet.updateWrite(cmdWriteInfo);

			mAccumilationCommandBuffer.setUpdated();
		}

		// Resize job buffer if needed.
		if (size_t max = (size_t(getMaxJobCount(frameIndex)) + 1) * sizeof(meshJob); max > mMeshletJobBuffer[frameIndex].getSize())
		{
			constexpr glm::uvec3 visDispatch{ 0, 1, 1 };

			mMeshletJobBuffer[frameIndex].destroy();

			error err = mMeshletJobBuffer[frameIndex].build(mVulkanCtx->iSubmit, &visDispatch, max, sizeof(glm::uvec3), true);
			if (err)
				return err;
		}

		if (mPositionRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mPositionRegistry.getWriteInfo(mBindings.positionsBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mPositionRegistry.setUpdated();
		}

		if (mNormalRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mNormalRegistry.getWriteInfo(mBindings.normalBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mNormalRegistry.setUpdated();
		}

		if (mTangentRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mTangentRegistry.getWriteInfo(mBindings.tangentBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mTangentRegistry.setUpdated();
		}

		if (mJointIndexRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mJointIndexRegistry.getWriteInfo(mBindings.jointIndexBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mJointIndexRegistry.setUpdated();
		}

		if (mWeightRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mWeightRegistry.getWriteInfo(mBindings.weightBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mWeightRegistry.setUpdated();
		}

		if (mIndexRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mIndexRegistry.getWriteInfo(mBindings.indexBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mIndexRegistry.setUpdated();
		}

		if (mPrimitiveRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mPrimitiveRegistry.getWriteInfo(mBindings.primitiveBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mPrimitiveRegistry.setUpdated();
		}

		if (mMeshletRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mMeshletRegistry.getWriteInfo(mBindings.meshletBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mMeshletRegistry.setUpdated();
		}

		if (mMeshletAttributesRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mMeshletAttributesRegistry.getWriteInfo(mBindings.meshletAttributesBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mMeshletAttributesRegistry.setUpdated();
		}

		if (mPerInstanceRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mPerInstanceRegistry.getWriteInfo(mBindings.perInstanceBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mPerInstanceRegistry.setUpdated();
		}

		if (mJointRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mJointRegistry.getWriteInfo(mBindings.jointsBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mJointRegistry.setUpdated();
		}

		if (mPerMeshRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mPerMeshRegistry.getWriteInfo(mBindings.perMeshBinding);
			mBufferDescriptorSet.updateWrite(writeInfo);
			mPerMeshRegistry.setUpdated();
		}

		if (mPointLightBuffer.needDescriptorUpdate())
		{
			auto info = mPointLightBuffer.getBufferInfo();
			auto writeInfo = descriptorSet::getWriteInfo(mBindings.pointLightBufferBinding, info);

			mBufferDescriptorSet.updateWrite(writeInfo);
			mPointLightBuffer.setUpdated();
		}

		if (mDirectionLightBuffer.needDescriptorUpdate())
		{
			auto info = mDirectionLightBuffer.getBufferInfo();
			auto writeInfo = descriptorSet::getWriteInfo(mBindings.directionLightBufferBinding, info);

			mBufferDescriptorSet.updateWrite(writeInfo);
			mDirectionLightBuffer.setUpdated();
		}

		// Update materials.
		if (mMaterialRegistry.needDescriptorUpdate())
		{
			auto writeInfo = mMaterialRegistry.getWriteInfo(mBindings.materialArrayBinding);
			mTextureDescriptorSet.updateWrite(writeInfo);
			mMaterialRegistry.setUpdated();
		}

		bool needDescriptorsUpdate = false;

		for (auto& buf : mMeshletJobBuffer)
			needDescriptorsUpdate |= buf.needDescriptorUpdate();

		if (needDescriptorsUpdate)
		{
			std::vector<VkDescriptorBufferInfo> bufferInfo{};

			for (auto& b : mMeshletJobBuffer)
				bufferInfo.push_back(VkDescriptorBufferInfo{ .buffer = b.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE });

			auto writeInfo = descriptorSet::getWriteInfo(mBindings.meshletJobBufferBinding, bufferInfo);
			mBufferDescriptorSet.updateWrite(writeInfo);

			for (auto& b : mMeshletJobBuffer)
				b.setUpdated();
		}

		return {};
	}

	error resourceManager::addToRender(const model& m, uint32_t frameIndex)
	{
		if (!mOpaqueCommandBuffers.contains(m.mat.pixelShader->hash()))
		{
			commandBuffer cmd{};

			cmd.init(mCtx, mVulkanCtx->device, mVulkanCtx->allocator, mVulkanCtx->iSubmit, mCtx->config.inner.graphics.framesInFlight);
			error err = cmd.build(mVulkanCtx->iSubmit);
			if (err)
				return err;

			mOpaqueCommandBuffers[m.mat.pixelShader->hash()] = cmd;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::cmdBuf, .cmdBuf = &mOpaqueCommandBuffers[m.mat.pixelShader->hash()] });
		}

		if (mOpaqueCommandBuffers[m.mat.pixelShader->hash()].instanceExists(m.id, frameIndex))
			return {};

		// Upload material.
		auto materialOffsets = mMaterialRegistry.addMaterials(m.mat);
		if (!materialOffsets)
			return materialOffsets.err();

		perInstanceAttr attr = m.instanceAttributes;
		attr.jointIndex = std::numeric_limits<uint32_t>::max();
		attr.jointOffset = std::numeric_limits<uint32_t>::max();

		// Upload animation data.
		if (m.animAsset.animationData && m.animAsset.animationData->size() != 0 && m.animAsset.jointData->size() != 0 && m.animAsset.skinData->size() != 0)
		{
			std::vector<glm::mat4> jointMatrices{};

			// Rest pose. 
			// Will get updated by ECS on the next frame with correct matrices.
			std::vector<animationState> states{};
			playActiveAnimations(0.0f, m.animAsset, states, jointMatrices);

			auto jointHandle = mJointRegistry.addBlock(
				m.id,
				jointMatrices.data(),
				jointMatrices.size() * sizeof(glm::mat4),
				mVulkanCtx->iSubmit
			);
			if (!jointHandle)
				return jointHandle.err();

			attr.jointIndex = jointHandle.value().bufferIndex;
			attr.jointOffset = jointHandle.value().offset / uint32_t(sizeof(glm::mat4));
		}

		attr.globalMaterialOffset = materialOffsets.value();

		auto perInstanceHandle = mPerInstanceRegistry.addBlock(
			m.id,
			&attr,
			sizeof(perInstanceAttr),
			mVulkanCtx->iSubmit
		);
		if (!perInstanceHandle)
			return perInstanceHandle.err();

		std::vector<commandBuffer::meshes> meshes{};
		meshes.reserve(m.meshData->size());

		commandBuffer::addInstanceParams addParams{
			.instanceID = m.id,
			.perInstanceHandle = perInstanceHandle.value(),
			.meshesData = meshes,
			.frameIndex = frameIndex,
		};

		for (int i = 0; i < m.meshData->size(); i++)
		{
			const mesh& crntMesh = m.meshData->operator[](i);
			perMeshAttributes crntMeshAttrs = m.perMeshData->operator[](i);

			bufferHandle vertexHandle{};
			// Upload common vertex attributes.
			auto handle = mPositionRegistry.addBlock(
				crntMesh.hash(),
				crntMesh.positions.data(),
				crntMesh.positions.size() * sizeof(glm::vec4),
				mVulkanCtx->iSubmit
			);
			if (!handle)
				return handle.err();

			handle = mNormalRegistry.addBlock(
				crntMesh.hash(),
				crntMesh.normal.data(),
				crntMesh.normal.size() * sizeof(glm::vec4),
				mVulkanCtx->iSubmit
			);
			if (!handle)
				return handle.err();

			handle = mTangentRegistry.addBlock(
				crntMesh.hash(),
				crntMesh.tangent.data(),
				crntMesh.tangent.size() * sizeof(glm::vec4),
				mVulkanCtx->iSubmit
			);
			if (!handle)
				return handle.err();

			vertexHandle = handle.value();

			bufferHandle weightHandle{
				.bufferIndex = std::numeric_limits<uint32_t>::max(),
			};
			// Upload skin data if needed.
			if (!crntMesh.jointIndices.empty() && !crntMesh.weights.empty())
			{
				handle = mJointIndexRegistry.addBlock(
					crntMesh.hash(),
					crntMesh.jointIndices.data(),
					crntMesh.jointIndices.size() * sizeof(glm::uvec4),
					mVulkanCtx->iSubmit
				);
				if (!handle)
					return handle.err();

				handle = mWeightRegistry.addBlock(
					crntMesh.hash(),
					crntMesh.weights.data(),
					crntMesh.weights.size() * sizeof(glm::vec4),
					mVulkanCtx->iSubmit
				);
				if (!handle)
					return handle.err();

				weightHandle = handle.value();
			}

			std::vector<meshlet> meshlets{};
			std::vector<meshletAttributes> meshletAttrs{};

			meshlets.reserve(crntMesh.meshlets.data.size());
			meshletAttrs.reserve(crntMesh.meshlets.data.size());

			for (auto& m : crntMesh.meshlets.data)
			{
				meshlets.push_back(m.m);
				meshletAttrs.push_back(m.attributes);
			}

			auto indexHandle = mIndexRegistry.addBlock(
				crntMesh.hash(),
				crntMesh.indices.data.data(),
				crntMesh.indices.data.size() * sizeof(uint32_t),
				mVulkanCtx->iSubmit
			);
			if (!indexHandle)
				return handle.err();

			auto primitivesHandle = mPrimitiveRegistry.addBlock(
				crntMesh.hash(),
				crntMesh.primitives.data.data(),
				crntMesh.primitives.data.size() * sizeof(uint32_t),
				mVulkanCtx->iSubmit
			);
			if (!primitivesHandle)
				return handle.err();

			for (auto& m : meshlets)
			{
				m.vertexBufferOffset = vertexHandle.offset / sizeof(glm::vec4);
				m.weightBufferOffset = weightHandle.offset / sizeof(glm::vec4);
				m.triangleBufferOffset += primitivesHandle.value().offset / uint32_t(sizeof(uint32_t));
				m.indexBufferOffset += indexHandle.value().offset / uint32_t(sizeof(uint32_t));

				m.vertexTriangleIndex = packUint16Uint16(vertexHandle.bufferIndex, primitivesHandle.value().bufferIndex);
				m.indexWeightIndex = packUint16Uint16(indexHandle.value().bufferIndex, weightHandle.bufferIndex);
			}

			handle = mMeshletAttributesRegistry.addBlock(
				crntMesh.hash(),
				meshletAttrs.data(),
				meshletAttrs.size() * sizeof(meshletAttributes),
				mVulkanCtx->iSubmit
			);
			if (!handle)
				return handle.err();

			handle = mMeshletRegistry.addBlock(
				crntMesh.hash(),
				meshlets.data(),
				meshlets.size() * sizeof(meshlet),
				mVulkanCtx->iSubmit
			);
			if (!handle)
				return handle.err();

			// Set perMeshAttributes.
			std::memcpy(crntMeshAttrs.meshletOffsets, crntMesh.meshlets.lodOffsets, MAX_LOD_LEVELS * sizeof(uint32_t));
			std::memcpy(crntMeshAttrs.lodErrors, crntMesh.meshlets.lodErrors, MAX_LOD_LEVELS * sizeof(float));

			uint32_t baseMeshletOffset = handle.value().offset / sizeof(meshlet);

			for (auto& offset : crntMeshAttrs.meshletOffsets)
				if (offset != std::numeric_limits<uint32_t>::max())
					offset += baseMeshletOffset;

			uint32_t maxLodLevels = 0;
			for (auto offset : crntMesh.meshlets.lodOffsets)
				if (offset != std::numeric_limits<uint32_t>::max())
					maxLodLevels++;

			crntMeshAttrs.meshletEndOffset = baseMeshletOffset + uint32_t(crntMesh.meshlets.data.size());
			crntMeshAttrs.meshletIndexLodLevelCount = packUint16Uint16(handle.value().bufferIndex, maxLodLevels);

			auto perMeshHandle = mPerMeshRegistry.addBlock(
				crntMesh.hash(),
				&crntMeshAttrs,
				sizeof(perMeshAttributes),
				mVulkanCtx->iSubmit
			);
			if (!perMeshHandle)
				return perMeshHandle.err();

			addParams.meshesData.push_back(
				commandBuffer::meshes{
					.meshID = crntMesh.hash(),
					.meshHandle = perMeshHandle.value(),
					.meshletHandle = handle.value(),
					.meshlets = crntMesh.meshlets,
				}
				);
		}

		if (m.mat.hasBlendMaterials())
		{
			error err = mAccumilationCommandBuffer.addInstance(addParams);
			if (err)
				return err;
		}

		// Have to add because some materials can have BLEND enabled for material but have opaque geometry too.
		// Cutoff goes here too.
		error err = mOpaqueCommandBuffers[m.mat.pixelShader->hash()].addInstance(addParams);
		if (err)
			return err;

		return {};
	}

	error resourceManager::updateInstance(const model& m, uint32_t frameIndex)
	{
		// Get material offsets or upload as new.
		auto materialOffsets = mMaterialRegistry.getMaterialsOffset(m.mat);
		if (!materialOffsets)
		{
			materialOffsets = mMaterialRegistry.addMaterials(m.mat);
			if (!materialOffsets)
				return materialOffsets.err();
		}

		// Form new instance attrs.
		perInstanceAttr attr = m.instanceAttributes;
		attr.globalMaterialOffset = materialOffsets.value();

		auto jointHandle = mJointRegistry.findBlock(m.id);
		if (jointHandle)
		{
			attr.jointIndex = jointHandle.value().bufferIndex;
			attr.jointOffset = jointHandle.value().offset / uint32_t(sizeof(glm::mat4));
		}

		return mPerInstanceRegistry.updateBlock(m.id, &attr, sizeof(perInstanceAttr), mVulkanCtx->iSubmit, frameIndex);
	}

	error resourceManager::updateAnimations(const UID uid, const std::vector<glm::mat4>& toUpd, uint32_t frameIndex)
	{
		return mJointRegistry.updateBlock(
			uid,
			toUpd.data(),
			toUpd.size() * sizeof(glm::mat4),
			mVulkanCtx->iSubmit,
			frameIndex
		);
	}

	void resourceManager::removeFromRender(const model& m, uint32_t frameIndex)
	{
		// Execute all schedulded deletes.
		mPositionRegistry.deleteScheduledBlocks(frameIndex);
		mNormalRegistry.deleteScheduledBlocks(frameIndex);
		mTangentRegistry.deleteScheduledBlocks(frameIndex);
		mJointIndexRegistry.deleteScheduledBlocks(frameIndex);
		mWeightRegistry.deleteScheduledBlocks(frameIndex);
		mIndexRegistry.deleteScheduledBlocks(frameIndex);
		mPrimitiveRegistry.deleteScheduledBlocks(frameIndex);
		mMeshletRegistry.deleteScheduledBlocks(frameIndex);
		// Has to be freed in lockstep with mMeshletRegistry: meshletOffset is derived from the
		// meshlet handle and used to index both buffers.
		mMeshletAttributesRegistry.deleteScheduledBlocks(frameIndex);
		mPerMeshRegistry.deleteScheduledBlocks(frameIndex);
		mPerInstanceRegistry.deleteScheduledBlocks(frameIndex);
		mJointRegistry.deleteScheduledBlocks(frameIndex);

		mMaterialRegistry.deleteScheduledMaterials(frameIndex);

		if (!mOpaqueCommandBuffers.contains(m.mat.pixelShader->hash()))
			return;

		mPerInstanceRegistry.scheduleDeleteBlock(m.id, frameIndex);

		std::vector<commandBuffer::meshes> meshes{};
		meshes.reserve(m.meshData->size());

		for (int i = 0; i < m.meshData->size(); i++)
		{

			const mesh& crntMesh = m.meshData->operator[](i);

			meshes.push_back(
				commandBuffer::meshes{
					.meshID = crntMesh.hash(),
					.meshlets = crntMesh.meshlets,
				}
				);
		}

		// Remove instance.
		mOpaqueCommandBuffers[m.mat.pixelShader->hash()].removeInstance(
			commandBuffer::removeInstanceParams{
				.instanceID = m.id,
				.meshesData = meshes,
				.frameIndex = frameIndex,
			}
			);

		mAccumilationCommandBuffer.removeInstance(
			commandBuffer::removeInstanceParams{
				.instanceID = m.id,
				.meshesData = meshes,
				.frameIndex = frameIndex,
			}
			);

		for (int i = 0; i < m.meshData->size(); i++)
		{
			auto& cmd = mOpaqueCommandBuffers[m.mat.pixelShader->hash()];

			const mesh& crntMesh = m.meshData->operator[](i);

			// Remove animation data.
			mJointRegistry.scheduleDeleteBlock(m.id, frameIndex);

			// Mesh isn't used.
			if (!cmd.meshIsUsed(crntMesh.hash(), frameIndex) && !mAccumilationCommandBuffer.meshIsUsed(crntMesh.hash(), frameIndex))
			{
				mPositionRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mNormalRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mTangentRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mJointIndexRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);
				mWeightRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mIndexRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mPrimitiveRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mMeshletRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mMeshletAttributesRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);

				mMaterialRegistry.scheduleDeleteMaterials(m.mat.hash(), frameIndex);

				mPerMeshRegistry.scheduleDeleteBlock(crntMesh.hash(), frameIndex);
			}
		}
	}

	error resourceManager::addLight(const light& l, uint32_t frameIndex)
	{
		switch (l.type)
		{
		case lightType::point:
		{
			pointLight d{ .color = l.color, .light = l.pointLight };
		
			error err = mPointLightBuffer.appendBlock(l.id, &d, sizeof(pointLight), mVulkanCtx->iSubmit, frameIndex);
			if (err)
				return err;

			break;
		}
		case lightType::direction:
		{
			directionLight d{ .color = l.color, .direction = l.direction };

			error err = mDirectionLightBuffer.appendBlock(l.id, &d, sizeof(directionLight), mVulkanCtx->iSubmit, frameIndex);
			if (err)
				return err;

			break;
		}
		}

		return {};
	}

	error resourceManager::updateLight(const light& l, uint32_t frameIndex)
	{
		switch (l.type)
		{
		case lightType::point:
		{
			pointLight d{ .color = l.color, .light = l.pointLight };

			error err = mPointLightBuffer.updateBlock(l.id, &d, sizeof(pointLight), mVulkanCtx->iSubmit, frameIndex);
			if (err)
				return err;

			break;
		}
		case lightType::direction:
		{
			directionLight d{ .color = l.color, .direction = l.direction };

			error err = mDirectionLightBuffer.updateBlock(l.id, &d, sizeof(directionLight), mVulkanCtx->iSubmit, frameIndex);
			if (err)
				return err;

			break;
		}
		}

		return {};
	}

	error resourceManager::removeLight(const light& l, uint32_t frameIndex)
	{
		switch (l.type)
		{
		case lightType::point:
			return mPointLightBuffer.deleteBlock(l.id, mVulkanCtx->iSubmit, frameIndex);
		case lightType::direction:
			return mDirectionLightBuffer.deleteBlock(l.id, mVulkanCtx->iSubmit, frameIndex);
		}

		return {};
	}

	void resourceManager::bindDescriptorSets(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint, VkPipelineLayout layout)
	{
		std::array<VkDescriptorSet, 2> set{
			mBufferDescriptorSet.getDescriptorSet().first,
			mTextureDescriptorSet.getDescriptorSet().first,
		};

		vkCmdBindDescriptorSets(cmd, bindPoint, layout, 0, 2, set.data(), 0, nullptr);
	}

	void resourceManager::transitionColorAttachmentImage(
		VkCommandBuffer cmd,
		VkImageLayout current,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStageMask,
		VkAccessFlags2 srcAccessMask,
		VkPipelineStageFlags2 dstStageMask,
		VkAccessFlags2 dstAccessMask
	) const
	{
		transitionImage(
			cmd,
			getColorAttachmentImage(false).img.image,
			getColorAttachmentImage(false).img.format,
			current,
			newLayout,
			srcStageMask,
			srcAccessMask,
			dstStageMask,
			dstAccessMask
		);

		if (mVulkanCtx->preset.msaa > 1)
		{
			transitionImage(
				cmd,
				getColorAttachmentImage(true).img.image,
				getColorAttachmentImage(true).img.format,
				current,
				newLayout,
				srcStageMask,
				srcAccessMask,
				dstStageMask,
				dstAccessMask
			);
		}
	}

	void resourceManager::transitionDepthImage(
		VkCommandBuffer cmd,
		VkImageLayout current,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStageMask,
		VkAccessFlags2 srcAccessMask,
		VkPipelineStageFlags2 dstStageMask,
		VkAccessFlags2 dstAccessMask
	) const
	{
		transitionImage(
			cmd,
			getDepthImage(false).img.image,
			getDepthImage(false).img.format,
			current,
			newLayout,
			srcStageMask,
			srcAccessMask,
			dstStageMask,
			dstAccessMask
		);

		if (mVulkanCtx->preset.msaa > 1)
		{
			transitionImage(
				cmd,
				getDepthImage(true).img.image,
				getDepthImage(true).img.format,
				current,
				newLayout,
				srcStageMask,
				srcAccessMask,
				dstStageMask,
				dstAccessMask
			);
		}
	}
	void resourceManager::transitionAccumImage(
		VkCommandBuffer cmd,
		VkImageLayout current,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStageMask,
		VkAccessFlags2 srcAccessMask,
		VkPipelineStageFlags2 dstStageMask,
		VkAccessFlags2 dstAccessMask
	) const
	{
		transitionImage(
			cmd,
			getAccumImage(false).img.image,
			getAccumImage(false).img.format,
			current,
			newLayout,
			srcStageMask,
			srcAccessMask,
			dstStageMask,
			dstAccessMask
		);

		if (mVulkanCtx->preset.msaa > 1)
		{
			transitionImage(
				cmd,
				getAccumImage(true).img.image,
				getAccumImage(true).img.format,
				current,
				newLayout,
				srcStageMask,
				srcAccessMask,
				dstStageMask,
				dstAccessMask
			);
		}
	}

	void resourceManager::transitionRevealImage(
		VkCommandBuffer cmd,
		VkImageLayout current,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStageMask,
		VkAccessFlags2 srcAccessMask,
		VkPipelineStageFlags2 dstStageMask,
		VkAccessFlags2 dstAccessMask
	) const
	{
		transitionImage(
			cmd,
			getRevealImage(false).img.image,
			getRevealImage(false).img.format,
			current,
			newLayout,
			srcStageMask,
			srcAccessMask,
			dstStageMask,
			dstAccessMask
		);

		if (mVulkanCtx->preset.msaa > 1)
		{
			transitionImage(
				cmd,
				getRevealImage(true).img.image,
				getRevealImage(true).img.format,
				current,
				newLayout,
				srcStageMask,
				srcAccessMask,
				dstStageMask,
				dstAccessMask
			);
		}
	}

	void resourceManager::transitionCurrentFrameHzbChainImages(VkCommandBuffer cmd, VkImageLayout current, VkImageLayout newLayout, VkPipelineStageFlags2 srcStageMask, VkAccessFlags2 srcAccessMask, VkPipelineStageFlags2 dstStageMask, VkAccessFlags2 dstAccessMask) const
	{
		for (auto& hzb : mCurrentFrameHZB)
		{
			transitionImage(
				cmd,
				hzb.img.image,
				hzb.img.format,
				current,
				newLayout,
				srcStageMask,
				srcAccessMask,
				dstStageMask,
				dstAccessMask
			);
		}
	}

	void resourceManager::transitionPrevFrameHzbChainImages(VkCommandBuffer cmd, VkImageLayout current, VkImageLayout newLayout, VkPipelineStageFlags2 srcStageMask, VkAccessFlags2 srcAccessMask, VkPipelineStageFlags2 dstStageMask, VkAccessFlags2 dstAccessMask) const
	{
		for (auto& hzb : mPrevFrameHZB)
		{
			transitionImage(
				cmd,
				hzb.img.image,
				hzb.img.format,
				current,
				newLayout,
				srcStageMask,
				srcAccessMask,
				dstStageMask,
				dstAccessMask
			);
		}
	}

	vulkanImage resourceManager::getColorAttachmentImage(bool needResolve) const
	{
		return needResolve ? mColorAttachmentResolveImage : mColorAttachmentImage;
	}

	vulkanImage resourceManager::getDepthImage(bool needResolve) const
	{
		return needResolve ? mDepthResolveImage : mDepthImage;
	}

	vulkanImage resourceManager::getAccumImage(bool needResolve) const
	{
		return needResolve ? mAccumResolveImage : mAccumImage;
	}

	vulkanImage resourceManager::getRevealImage(bool needResolve) const
	{
		return needResolve ? mRevealResolveImage : mRevealImage;
	}

	vulkanImage resourceManager::getClipMap() const
	{
		return mClipMap;
	}

	std::span<vulkanImage> resourceManager::getPrevFrameHZB()
	{
		return mPrevFrameHZB;
	}

	std::span<vulkanImage> resourceManager::getCurrentFrameHZB()
	{
		return mCurrentFrameHZB;
	}

	const std::map<UID, commandBuffer>& resourceManager::getOpaqueCmdBuffers() const
	{
		return mOpaqueCommandBuffers;
	}

	const commandBuffer* resourceManager::getOpaqueCmdBuffer(UID pixelShaderID) const
	{
		auto it = mOpaqueCommandBuffers.find(pixelShaderID);
		return it == mOpaqueCommandBuffers.end() ? nullptr : &it->second;
	}

	const commandBuffer& resourceManager::getAccumilationCmdBuffer() const
	{
		return mAccumilationCommandBuffer;
	}

	const vulkanBuffer& resourceManager::getCompactBuffer(uint32_t frameIndex) const
	{
		return mCompactBuffer[frameIndex];
	}

	const vulkanBuffer& resourceManager::getMeshletJobBuffer(uint32_t frameIndex) const
	{
		return mMeshletJobBuffer[frameIndex];
	}

	const vulkanBuffer& resourceManager::getLightJobBuffer(uint32_t frameIndex) const
	{
		return mLightJobBuffer[frameIndex];
	}

	const vulkanBuffer& resourceManager::getLightCellNodeBuffer(uint32_t frameIndex) const
	{
		return mLightCellNodeBuffer[frameIndex];
	}

	const vulkanBuffer& resourceManager::getActiveLightCellsBuffer(uint32_t frameIndex) const
	{
		return mActiveCellsBuffer[frameIndex];
	}

	const vulkanBuffer& resourceManager::getLightCellBuffer(uint32_t frameIndex) const
	{
		return mCellBuffer[frameIndex];
	}

	const vulkanBuffer& resourceManager::getLinebuffer() const
	{
		return mLineBuffer;
	}

	const uint32_t resourceManager::getCompactCapacity() const
	{
		return mCompactCapacity / sizeof(glm::uvec4);
	}

	error resourceManager::changeViewPort(uint32_t width, uint32_t height)
	{
		destroyViewPortDependantResources();

		error err = buildViewPortDependantResources(width, height);
		if (err)
			return err;

		updateWriteAfterViewPortChange();

		return {};
	}

	error resourceManager::addLine(line l)
	{
		error err = mLineBuffer.updateBuffer(mVulkanCtx->iSubmit, &l, sizeof(line), mLineBuffer.getLoadedBytes());
		if (err && err.is(errCodeBufferOverFlow))
		{
			vulkanBuffer newBuf{};

			newBuf.init(mVulkanCtx->device, mVulkanCtx->allocator, { true, false });

			err = newBuf.build(mVulkanCtx->iSubmit, mLineBuffer, mLineBuffer.getLoadedBytes() * 2, false);
			if (err)
				return err;

			mLineBuffer.destroy();

			mLineBuffer = newBuf;
		}
		if (err)
			return err;

		err = mLineBuffer.updateBuffer(mVulkanCtx->iSubmit, &l, sizeof(line), mLineBuffer.getLoadedBytes());
		if (err)
			return err;

		return {};
	}

	error resourceManager::updatePerDrawBuffer(perDrawData data, uint32_t frameIndex)
	{
		mUboPerDrawBuffer[frameIndex].markBytesAsDead(sizeof(perDrawData));

		return mUboPerDrawBuffer[frameIndex].updateBuffer(
			mVulkanCtx->iSubmit,
			&data,
			sizeof(perDrawData),
			0
		);
	}

	error resourceManager::buildResources(uint32_t width, uint32_t height)
	{
		// Buffers.
		mPositionRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mNormalRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mTangentRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mJointIndexRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mWeightRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mIndexRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mPrimitiveRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mMeshletRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mMeshletAttributesRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mPerMeshRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator);
		// Updated each frame used as MAPPED.
		mPerInstanceRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator, { true, false }, mCtx->config.inner.graphics.framesInFlight);
		mJointRegistry.init(mVulkanCtx->device, mVulkanCtx->allocator, { true, false }, mCtx->config.inner.graphics.framesInFlight);
		mAccumilationCommandBuffer.init(mCtx, mVulkanCtx->device, mVulkanCtx->allocator, mVulkanCtx->iSubmit, mCtx->config.inner.graphics.framesInFlight);
		mLineBuffer.init(mVulkanCtx->device, mVulkanCtx->allocator, { true, false });
		mPointLightBuffer.init(mCtx, mVulkanCtx->device, mVulkanCtx->allocator, mCtx->config.inner.graphics.framesInFlight, (2 << 13) * sizeof(pointLight));
		mDirectionLightBuffer.init(mCtx, mVulkanCtx->device, mVulkanCtx->allocator, mCtx->config.inner.graphics.framesInFlight, (2 << 13) * sizeof(pointLight));

		error err = mPointLightBuffer.build(mVulkanCtx->iSubmit);
		if (err)
			return err;

		err = mDirectionLightBuffer.build(mVulkanCtx->iSubmit);
		if (err)
			return err;

		err = mAccumilationCommandBuffer.build(mVulkanCtx->iSubmit);
		if (err)
			return err;

		err = mLineBuffer.build(mVulkanCtx->iSubmit, nullptr, sizeof(glm::vec3) * 2 * 5000, 0);
		if (err)
			return err;

		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mPositionRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mNormalRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mTangentRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mJointIndexRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mWeightRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mIndexRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mPrimitiveRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mMeshletRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mMeshletAttributesRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mPerInstanceRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mJointRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::buffRegistry, .buffRegistry = &mPerMeshRegistry });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::cmdBuf, .cmdBuf = &mAccumilationCommandBuffer });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mLineBuffer });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::seqBuf, .seqBuf = &mPointLightBuffer });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::seqBuf, .seqBuf = &mDirectionLightBuffer });

		// Init visability buffers.
		constexpr glm::uvec4 visDispatch{ 0, 1, 1, 0 };

		mCompactBuffer.resize(mCtx->config.inner.graphics.framesInFlight);

		for (uint32_t i = 0; i < mCtx->config.inner.graphics.framesInFlight; i++)
		{
			mCompactBuffer[i].init(mVulkanCtx->device, mVulkanCtx->allocator);

			err = mCompactBuffer[i].build(mVulkanCtx->iSubmit, &visDispatch, mCompactCapacity, sizeof(glm::uvec3), true);
			if (err)
				return err;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mCompactBuffer[i] });
		}

		mUboPerDrawBuffer.resize(mCtx->config.inner.graphics.framesInFlight);

		for (uint32_t i = 0; i < mCtx->config.inner.graphics.framesInFlight; i++)
		{
			mUboPerDrawBuffer[i].init(mVulkanCtx->device, mVulkanCtx->allocator, { true, false });

			error err = mUboPerDrawBuffer[i].buildAsUBO(mVulkanCtx->iSubmit, nullptr, sizeof(perDrawData), 0);
			if (err)
				return err;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mUboPerDrawBuffer[i] });
		}

		mMeshletJobBuffer.resize(mCtx->config.inner.graphics.framesInFlight);

		for (uint32_t i = 0; i < mCtx->config.inner.graphics.framesInFlight; i++)
		{
			mMeshletJobBuffer[i].init(mVulkanCtx->device, mVulkanCtx->allocator, { false, false });

			error err = mMeshletJobBuffer[i].build(mVulkanCtx->iSubmit, &visDispatch, 2 << 24, sizeof(glm::uvec4), true);
			if (err)
				return err;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mMeshletJobBuffer[i] });
		}

		mLightJobBuffer.resize(mCtx->config.inner.graphics.framesInFlight);
		mCellBuffer.resize(mCtx->config.inner.graphics.framesInFlight);
		mLightCellNodeBuffer.resize(mCtx->config.inner.graphics.framesInFlight);
		mActiveCellsBuffer.resize(mCtx->config.inner.graphics.framesInFlight);

		// Light culling buffers.
		uint32_t cellBufferSize = uint32_t(sizeof(lightCell) * std::pow(mCtx->config.inner.graphics.lightGridExtent / mCtx->config.inner.graphics.lightCellSize, 3));

		constexpr std::array<uint32_t, 5> activeCellHeader{ 0, 1, 1, 0, 0 };

		for (uint32_t i = 0; i < mCtx->config.inner.graphics.framesInFlight; i++)
		{
			mLightJobBuffer[i].init(mVulkanCtx->device, mVulkanCtx->allocator, { false, false });

			error err = mLightJobBuffer[i].build(mVulkanCtx->iSubmit, &visDispatch, 2 << 23, sizeof(glm::uvec4), true);
			if (err)
				return err;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mLightJobBuffer[i] });

			mCellBuffer[i].init(mVulkanCtx->device, mVulkanCtx->allocator, { false, false });

			err = mCellBuffer[i].build(mVulkanCtx->iSubmit, nullptr, cellBufferSize, 0);
			if (err)
				return err;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mCellBuffer[i] });

			mLightCellNodeBuffer[i].init(mVulkanCtx->device, mVulkanCtx->allocator, { false, false });

			err = mLightCellNodeBuffer[i].build(mVulkanCtx->iSubmit, nullptr, 2 << 23, 0);
			if (err)
				return err;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mLightCellNodeBuffer[i] });
			
			mActiveCellsBuffer[i].init(mVulkanCtx->device, mVulkanCtx->allocator, { false, false });

			err = mActiveCellsBuffer[i].build(mVulkanCtx->iSubmit, &activeCellHeader, cellBufferSize + sizeof(activeCellHeader), sizeof(activeCellHeader), true);
			if (err)
				return err;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkanBuf, .vulkanBuf = &mActiveCellsBuffer[i] });
		}

		// Textures.
		auto samp = descriptorSet::createSampler(mVulkanCtx->device, float(mVulkanCtx->preset.anisotropicFiltering));
		if (!samp)
			return samp.err();

		mSampler = samp.value();

		auto defaultMat = mCtx->mAmanager->loadDetaultMaterial();
		if (!defaultMat)
			return defaultMat.err();

		err = mMaterialRegistry.init(mSampler, defaultMat.value());
		if (err)
			return err;

		mClipMap.init(mVulkanCtx->device, mVulkanCtx->allocator);

		err = mClipMap.build(
			mVulkanCtx->iSubmit,
			VkExtent3D{
				.width = mCtx->config.inner.graphics.clipMapResolution,
				.height = mCtx->config.inner.graphics.clipMapResolution,
				.depth = mCtx->config.inner.graphics.clipMapResolution,
			},
			VK_FORMAT_R8G8B8A8_UNORM,
			VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
			false,
			VK_SAMPLE_COUNT_1_BIT,
			VK_IMAGE_LAYOUT_GENERAL,
			false,
			VK_IMAGE_TYPE_3D
			);
		if (err)
			return err;

		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::vulkImg, .img = &mClipMap });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::sampler, .sampler = &mSampler });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::matReg, .matReg = &mMaterialRegistry });

		return buildViewPortDependantResources(width, height);
	}

	error resourceManager::buildViewPortDependantResources(uint32_t width, uint32_t height)
	{
		VkExtent3D colorAttachmentExtent = {
			width,
			height,
			1
		};

		VkImageUsageFlags drawImageUsages{};
		drawImageUsages |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
		drawImageUsages |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
		drawImageUsages |= VK_IMAGE_USAGE_STORAGE_BIT;
		drawImageUsages |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		drawImageUsages |= VK_IMAGE_USAGE_SAMPLED_BIT;

		VkImageUsageFlags depthImageUsages{};
		depthImageUsages |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
		depthImageUsages |= VK_IMAGE_USAGE_SAMPLED_BIT;

		mColorAttachmentImage.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mColorAttachmentResolveImage.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mDepthImage.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mDepthResolveImage.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mAccumImage.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mAccumResolveImage.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mRevealImage.init(mVulkanCtx->device, mVulkanCtx->allocator);
		mRevealResolveImage.init(mVulkanCtx->device, mVulkanCtx->allocator);

		error err = mColorAttachmentImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_R16G16B16A16_SFLOAT, drawImageUsages, false, sampleCounts(mVulkanCtx->preset.msaa), VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		err = mColorAttachmentResolveImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_R16G16B16A16_SFLOAT, drawImageUsages, false, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		err = mDepthImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_D32_SFLOAT, depthImageUsages, false, sampleCounts(mVulkanCtx->preset.msaa), VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		err = mDepthResolveImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_D32_SFLOAT, depthImageUsages, false, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		// Build images for OIT.
		const VkImageUsageFlags weightedUsages = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;

		err = mAccumImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_R16G16B16A16_SFLOAT, weightedUsages, false, sampleCounts(mVulkanCtx->preset.msaa), VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		err = mAccumResolveImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_R16G16B16A16_SFLOAT, weightedUsages, false, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		err = mRevealImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_R16G16B16A16_SFLOAT, weightedUsages, false, sampleCounts(mVulkanCtx->preset.msaa), VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		err = mRevealResolveImage.build(mVulkanCtx->iSubmit, colorAttachmentExtent, VK_FORMAT_R16G16B16A16_SFLOAT, weightedUsages, false, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (err)
			return err;

		// Build HZB.
		uint32_t mip0Width = (std::max)(1u, width >> 1);
		uint32_t mip0Height = (std::max)(1u, height >> 1);

		uint32_t hzbMipLevels = static_cast<uint32_t>(std::floor(std::log2((std::max)(mip0Width, mip0Height))));

		mCurrentFrameHZB.resize(hzbMipLevels);

		VkExtent3D mipExtent = { mip0Width, mip0Height, 1 };

		for (uint32_t l = 0; l < hzbMipLevels; l++)
		{
			const uint32_t mipWidth = (std::max)(1u, width >> (l + 1));
			const uint32_t mipHeight = (std::max)(1u, height >> (l + 1));

			vulkanImage currentDepth{};

			currentDepth.init(mVulkanCtx->device, mVulkanCtx->allocator);

			mipExtent.width = mipWidth;
			mipExtent.height = mipHeight;

			err = currentDepth.build(mVulkanCtx->iSubmit, mipExtent, VK_FORMAT_R32_SFLOAT, VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, false, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_LAYOUT_GENERAL);
			if (err)
				return err;

			mCurrentFrameHZB[l] = std::move(currentDepth);
		}

		mPrevFrameHZB.resize(hzbMipLevels);

		for (uint32_t l = 0; l < hzbMipLevels; l++)
		{
			const uint32_t mipWidth = (std::max)(1u, width >> (l + 1));
			const uint32_t mipHeight = (std::max)(1u, height >> (l + 1));

			vulkanImage currentDepth{};

			currentDepth.init(mVulkanCtx->device, mVulkanCtx->allocator);

			mipExtent.width = mipWidth;
			mipExtent.height = mipHeight;

			err = currentDepth.build(mVulkanCtx->iSubmit, mipExtent, VK_FORMAT_R32_SFLOAT, VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, false, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_LAYOUT_GENERAL);
			if (err)
				return err;

			mPrevFrameHZB[l] = std::move(currentDepth);
		}

		return {};
	}

	error resourceManager::buildDescriptors()
	{
		error err = mBufferDescriptorSet.init(
			mVulkanCtx->device,
			mVulkanCtx->physicalDevice,
			poolConstraints{
				.maxRWImageDescriptors = mVulkanCtx->deviceLimits.maxRWImage,
				.maxSampledImageDescriptors = mVulkanCtx->deviceLimits.maxSampledImage,
				.maxCombinedImageDescriptors = mVulkanCtx->deviceLimits.maxCombinedImageSamplers,
				.maxBuffersDescriptors = mVulkanCtx->deviceLimits.maxStorageBuffers,
				.maxUniformBuffersDescriptors = mVulkanCtx->deviceLimits.maxUniformBuffers,
			}
			);
		if (err)
			return err;

		err = mTextureDescriptorSet.init(
			mVulkanCtx->device,
			mVulkanCtx->physicalDevice,
			poolConstraints{
				.maxRWImageDescriptors = mVulkanCtx->deviceLimits.maxRWImage,
				.maxSampledImageDescriptors = mVulkanCtx->deviceLimits.maxSampledImage,
				.maxCombinedImageDescriptors = mVulkanCtx->deviceLimits.maxCombinedImageSamplers,
				.maxBuffersDescriptors = mVulkanCtx->deviceLimits.maxStorageBuffers,
				.maxUniformBuffersDescriptors = mVulkanCtx->deviceLimits.maxUniformBuffers,
			}
			);
		if (err)
			return err;

		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::descSet, .descSet = &mBufferDescriptorSet });
		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::descSet, .descSet = &mTextureDescriptorSet });

		// Buffers bindings.
		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.positionsBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.normalBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.tangentBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.jointIndexBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.weightBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.perInstanceBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.cmdOpaqueBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.meshletJobBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.cmdAccumilationBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.indexBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.primitiveBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.meshletBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.meshletAttributesBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.jointsBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.perMeshBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.compactBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.lineBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.perDrawBufferUboBinding, mVulkanCtx->deviceLimits.maxUniformBuffers / mBindings.uniformBufferBindings, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.pointLightBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.directionLightBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.cellBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.lightCellNodeBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.activeCellsBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		mBufferDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.lightJobBufferBinding, mVulkanCtx->deviceLimits.maxStorageBuffers / mBindings.storageBufferBindings, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
			)
		);

		// Texture bindings.
		mTextureDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.accumBinding, mVulkanCtx->deviceLimits.maxCombinedImageSamplers / mBindings.combinedSampledImageBindings, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
			)
		);

		mTextureDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.revealBinding, mVulkanCtx->deviceLimits.maxCombinedImageSamplers / mBindings.combinedSampledImageBindings, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
			)
		);

		mTextureDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.materialArrayBinding, mVulkanCtx->deviceLimits.maxCombinedImageSamplers / mBindings.combinedSampledImageBindings, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
			)
		);

		mTextureDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.clipMapBinding, mVulkanCtx->deviceLimits.maxSampledImage / mBindings.storageImageBindings, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
			)
		);

		mTextureDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.orignalZBufferBinding, mVulkanCtx->deviceLimits.maxSampledImage / mBindings.combinedSampledImageBindings, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
			)
		);

		mTextureDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.prevFrameHzbBinding, mVulkanCtx->deviceLimits.maxRWImage / mBindings.storageImageBindings, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
			)
		);

		mTextureDescriptorSet.addBinding(
			descriptorSet::getLayoutBindingInfo(
				mBindings.currentFrameHzbBinding, mVulkanCtx->deviceLimits.maxRWImage / mBindings.storageImageBindings, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
			)
		);

		err = mBufferDescriptorSet.build(VK_SHADER_STAGE_ALL, mBindings.storageBufferBindings + mBindings.uniformBufferBindings);
		if (err)
			return err;

		err = mTextureDescriptorSet.build(VK_SHADER_STAGE_ALL, mBindings.storageImageBindings + mBindings.combinedSampledImageBindings);
		if (err)
			return err;

		// Set unchanged resource descriptors.
		{
			std::vector<VkDescriptorBufferInfo> bufferInfo{};

			for (auto& b : mUboPerDrawBuffer)
				bufferInfo.push_back(VkDescriptorBufferInfo{ .buffer = b.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE });

			auto writeInfo = descriptorSet::getWriteInfo(mBindings.perDrawBufferUboBinding, bufferInfo, true);
			mBufferDescriptorSet.updateWrite(writeInfo);

			bufferInfo.clear();

			for (auto& b : mCompactBuffer)
				bufferInfo.push_back(VkDescriptorBufferInfo{ .buffer = b.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE });

			writeInfo = descriptorSet::getWriteInfo(mBindings.compactBufferBinding, bufferInfo);
			mBufferDescriptorSet.updateWrite(writeInfo);

			std::vector<VkDescriptorImageInfo> clipMapInfo{ VkDescriptorImageInfo{} };
			clipMapInfo.front().imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			clipMapInfo.front().imageView = mClipMap.img.view;

			std::vector<VkWriteDescriptorSet> wSet = descriptorSet::getWriteInfo(mBindings.clipMapBinding, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, clipMapInfo);
			
			mTextureDescriptorSet.updateWrite(wSet);

			// Light buffers.
			bufferInfo.clear();
			for (auto& b : mCellBuffer)
				bufferInfo.push_back(VkDescriptorBufferInfo{ .buffer = b.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE });

			writeInfo = descriptorSet::getWriteInfo(mBindings.cellBufferBinding, bufferInfo);
			mBufferDescriptorSet.updateWrite(writeInfo);

			bufferInfo.clear();
			for (auto& b : mLightCellNodeBuffer)
				bufferInfo.push_back(VkDescriptorBufferInfo{ .buffer = b.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE });

			writeInfo = descriptorSet::getWriteInfo(mBindings.lightCellNodeBufferBinding, bufferInfo);
			mBufferDescriptorSet.updateWrite(writeInfo);

			bufferInfo.clear();
			for (auto& b : mActiveCellsBuffer)
				bufferInfo.push_back(VkDescriptorBufferInfo{ .buffer = b.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE });

			writeInfo = descriptorSet::getWriteInfo(mBindings.activeCellsBufferBinding, bufferInfo);
			mBufferDescriptorSet.updateWrite(writeInfo);

			bufferInfo.clear();
			for (auto& b : mLightJobBuffer)
				bufferInfo.push_back(VkDescriptorBufferInfo{ .buffer = b.getBuffer().buffer, .offset = 0, .range = VK_WHOLE_SIZE });

			writeInfo = descriptorSet::getWriteInfo(mBindings.lightJobBufferBinding, bufferInfo);
			mBufferDescriptorSet.updateWrite(writeInfo);
		}

		updateWriteAfterViewPortChange();

		return {};
	}

	void resourceManager::updateWriteAfterViewPortChange()
	{
		std::vector<VkDescriptorImageInfo> originalZInfo{ VkDescriptorImageInfo{} };
		originalZInfo.front().imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		originalZInfo.front().imageView = getDepthImage(mVulkanCtx->preset.msaa > 1).img.view;

		std::vector<VkWriteDescriptorSet> wSet = descriptorSet::getWriteInfo(mBindings.orignalZBufferBinding, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, originalZInfo);

		mTextureDescriptorSet.updateWrite(wSet);

		std::vector<VkDescriptorImageInfo> hzbInfo{};

		for (auto& h : mPrevFrameHZB)
		{
			VkDescriptorImageInfo imgInfo{
				.imageView = h.img.view,
				.imageLayout = VK_IMAGE_LAYOUT_GENERAL,
			};

			hzbInfo.push_back(std::move(imgInfo));
		}

		wSet = descriptorSet::getWriteInfo(mBindings.prevFrameHzbBinding, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, hzbInfo);

		mTextureDescriptorSet.updateWrite(wSet);

		hzbInfo.clear();

		for (auto& h : mCurrentFrameHZB)
		{
			VkDescriptorImageInfo imgInfo{
				.imageView = h.img.view,
				.imageLayout = VK_IMAGE_LAYOUT_GENERAL,
			};

			hzbInfo.push_back(std::move(imgInfo));
		}

		wSet = descriptorSet::getWriteInfo(mBindings.currentFrameHzbBinding, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, hzbInfo);

		mTextureDescriptorSet.updateWrite(wSet);

		std::vector<VkDescriptorImageInfo> info{ VkDescriptorImageInfo{} };
		info.front().sampler = mSampler;
		info.front().imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		info.front().imageView = getAccumImage(mVulkanCtx->preset.msaa > 1).img.view;

		wSet = descriptorSet::getWriteInfo(mBindings.accumBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, info);

		mTextureDescriptorSet.updateWrite(wSet);

		info.front().sampler = mSampler;
		info.front().imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		info.front().imageView = getRevealImage(mVulkanCtx->preset.msaa > 1).img.view;

		wSet = descriptorSet::getWriteInfo(mBindings.revealBinding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, info);

		mTextureDescriptorSet.updateWrite(wSet);
	}

	void resourceManager::destroyViewPortDependantResources()
	{
		mAccumImage.destroy();
		mRevealImage.destroy();
		mAccumResolveImage.destroy();
		mRevealResolveImage.destroy();
		mColorAttachmentImage.destroy();
		mColorAttachmentResolveImage.destroy();
		mDepthImage.destroy();
		mDepthResolveImage.destroy();

		for (auto& v : mPrevFrameHZB)
			v.destroy();

		for (auto& v : mCurrentFrameHZB)
			v.destroy();
	}

	uint32_t resourceManager::getMaxCmdBufferSize(uint32_t frameIndex) const
	{
		uint32_t opaque{};
		for (auto& [_, v] : mOpaqueCommandBuffers)
			opaque += v.getCommandBufferLoadedSize(frameIndex);

		return std::max(opaque, mAccumilationCommandBuffer.getCommandBufferLoadedSize(frameIndex));
	}

	uint32_t resourceManager::getMaxJobCount(uint32_t frameIndex) const
	{
		uint32_t opaque{};
		for (auto& [_, v] : mOpaqueCommandBuffers)
			opaque += v.getMaxJobCount(frameIndex);

		return std::max(opaque, mAccumilationCommandBuffer.getMaxJobCount(frameIndex));
	}

	void resourceManager::copyCurrentHzbToPrev(VkCommandBuffer cmd) const
	{
		for (size_t l = 0; l < mCurrentFrameHZB.size(); l++)
		{
			const allocatedImage& src = mCurrentFrameHZB[l].img;
			const allocatedImage& dst = mPrevFrameHZB[l].img;

			pipelineImageBarrier(
				cmd,
				src.image,
				src.format,
				VK_IMAGE_LAYOUT_GENERAL,
				VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
				VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT,
				VK_PIPELINE_STAGE_2_COPY_BIT,
				VK_ACCESS_2_TRANSFER_READ_BIT
			);

			pipelineImageBarrier(
				cmd,
				dst.image,
				dst.format,
				VK_IMAGE_LAYOUT_GENERAL,
				VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
				VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT,
				VK_PIPELINE_STAGE_2_COPY_BIT,
				VK_ACCESS_2_TRANSFER_WRITE_BIT
			);

			VkImageCopy region{};
			region.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
			region.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
			region.extent = src.extent;

			vkCmdCopyImage(cmd, src.image, VK_IMAGE_LAYOUT_GENERAL, dst.image, VK_IMAGE_LAYOUT_GENERAL, 1, &region);

			pipelineImageBarrier(
				cmd,
				dst.image,
				dst.format,
				VK_IMAGE_LAYOUT_GENERAL,
				VK_PIPELINE_STAGE_2_COPY_BIT,
				VK_ACCESS_2_TRANSFER_WRITE_BIT,
				VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
				VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT
			);
		}
	}

	const uint32_t resourceManager::getPointLightCount(uint32_t frameIndex) const
	{
		return mPointLightBuffer.getBufferLoadedSize(frameIndex) / sizeof(pointLight);
	}

	const uint32_t resourceManager::getDirectionLightCount(uint32_t frameIndex) const
	{
		return mDirectionLightBuffer.getBufferLoadedSize(frameIndex) / sizeof(directionLight);
	}
}