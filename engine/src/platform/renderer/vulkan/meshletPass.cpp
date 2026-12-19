#include <pch.h>

#include "meshletPass.h"

namespace engine
{
	error meshletPass::init(
		std::shared_ptr<context> ctx,
		std::shared_ptr<vulkanContext> vulkanContext,
		std::shared_ptr<resourceManager> resourceManager,
		std::shared_ptr<cullingPass> cullPass
	)
	{
		mCtx = ctx;
		mResourceManager = resourceManager;
		mVulkanCtx = vulkanContext;
		mCullingPass = cullPass;

		error err = initBlendingPipelines();
		if (err)
			return err;

		return {};
	}

	error meshletPass::destroy()
	{
		return {};
	}

	error meshletPass::createPipeline(const model& m)
	{
		if (!mOpaquePipelines.contains(m.mat.pixelShader->hash()))
		{
			auto meshShader = mCtx->mAmanager->getDefaultMeshShader();
			if (!meshShader)
				return meshShader.err();

			graphicsPipeline pipeline{};

			pipeline.init(mVulkanCtx->device, graphicsPipeline::pipelineType::opaque);

			error err = pipeline.build(
				m.mat.pixelShader,
				meshShader.value(),
				nullptr,
				{ mResourceManager->getBufferDescriptorSet().second, mResourceManager->getTextureDescriptorSet().second },
				mResourceManager->getDepthImage(false).img.format,
				{ mResourceManager->getColorAttachmentImage(false).img.format },
				sampleCounts(mVulkanCtx->preset.msaa)
			);
			if (err)
				return err;

			mOpaquePipelines[m.mat.pixelShader->hash()] = pipeline;

			mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::graphicsPipe, .graphicsPipe = &mOpaquePipelines[m.mat.pixelShader->hash()] });
		}

		return {};
	}

	error meshletPass::initBlendingPipelines()
	{
		auto meshlets = mCtx->mAmanager->getDefaultAccumilateMeshShader();
		if (!meshlets)
			return meshlets.err();

		auto pixel = mCtx->mAmanager->getDefaultAccumilatePixelShader();
		if (!pixel)
			return pixel.err();

		mAccumilationPipeline.init(mVulkanCtx->device, graphicsPipeline::pipelineType::accumilation);

		error err = mAccumilationPipeline.build(
			pixel.value(),
			meshlets.value(),
			nullptr,
			{ mResourceManager->getBufferDescriptorSet().second, mResourceManager->getTextureDescriptorSet().second },
			mResourceManager->getDepthImage(false).img.format,
			{ mResourceManager->getAccumImage(false).img.format, mResourceManager->getRevealImage(false).img.format },
			sampleCounts(mVulkanCtx->preset.msaa)
		);
		if (err)
			return err;

		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::graphicsPipe, .graphicsPipe = &mAccumilationPipeline });

		meshlets = mCtx->mAmanager->getDefaultCompositeMeshShader();
		if (!meshlets)
			return meshlets.err();

		auto task = mCtx->mAmanager->getDefaultCompositeTaskShader();
		if (!task)
			return task.err();

		pixel = mCtx->mAmanager->getDefaultCompositePixelShader();
		if (!pixel)
			return pixel.err();

		mCompositePipeline.init(mVulkanCtx->device, graphicsPipeline::pipelineType::composite);

		err = mCompositePipeline.build(
			pixel.value(),
			meshlets.value(),
			task.value(),
			{ mResourceManager->getBufferDescriptorSet().second, mResourceManager->getTextureDescriptorSet().second },
			mResourceManager->getDepthImage(false).img.format,
			{ mResourceManager->getColorAttachmentImage(false).img.format },
			sampleCounts(mVulkanCtx->preset.msaa)
		);
		if (err)
			return err;

		mVulkanCtx->delQueue.addDestroyTask(destroyTask{ .type = handleType::graphicsPipe, .graphicsPipe = &mCompositePipeline });

		return {};
	}

	error meshletPass::opaquePass(VkCommandBuffer cmd, renderer::renderParams in, uint32_t frameIndex)
	{
		uint32_t cmdBufferIndex = 0;
		for (auto& [k, cmdBuffer] : mResourceManager->getOpaqueCmdBuffers())
		{
			if (auto it = mOpaquePipelines.find(k); it != mOpaquePipelines.end())
			{
				auto [pipeline, pipelineLayout] = it->second.getPipeline();

				uint32_t cmdBufSize = uint32_t(cmdBuffer.getCmdBuffer(frameIndex).getLoadedBytes());
				uint32_t cmdBufferCount = uint32_t(cmdBufSize / sizeof(meshShaderCMD));

				// Has to render.
				if (cmdBufferCount > 0)
				{
					// FIRST PASS.
					{
						vkCmdFillBuffer(cmd, mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer, 0, sizeof(uint32_t), 0u);

						pipelineBufferBarier(
							cmd, mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_CLEAR_BIT,
							VK_ACCESS_2_TRANSFER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(sizeof(uint32_t)),
							0
						);

						error err = mCullingPass->cullMeshes(
							cmd,
							in,
							cullingPass::cullMeshletsParams{
								.cullStage = FIRST_OPAQUE_PASS_FLAG_BIT,
								.opaqueCmdBufferIndex = cmdBufferIndex * mCtx->config.inner.graphics.framesInFlight,
								.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
								.meshCount = cmdBufferCount,
								.compactCapacity = mResourceManager->getCompactCapacity(),
							},
							frameIndex
							);
						if (err)
							return err;

						// Wait for compute call to finish it writes into job buffer.
						pipelineBufferBarier(
							cmd,
							mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(mResourceManager->getMeshletJobBuffer(frameIndex).getSize()),
							0
						);

						vkCmdFillBuffer(cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer, 0, sizeof(uint32_t), 0u);

						pipelineBufferBarier(
							cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_CLEAR_BIT,
							VK_ACCESS_2_TRANSFER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(sizeof(uint32_t)),
							0
						);

						// Compact cmd buffer to visability buffer.
						err = mCullingPass->cullMeshlets(
							cmd,
							in,
							cullingPass::cullMeshletsParams{
								.cullStage = FIRST_OPAQUE_PASS_FLAG_BIT,
								.opaqueCmdBufferIndex = cmdBufferIndex * mCtx->config.inner.graphics.framesInFlight,
								.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
								.meshCount = cmdBufferCount,
								.compactCapacity = mResourceManager->getCompactCapacity(),
								.dispatchBuffer = mResourceManager->getMeshletJobBuffer(frameIndex),
							},
							frameIndex
							);
						if (err)
							return err;

						pipelineBufferBarier(
							cmd,
							mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT | VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT,
							VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(mResourceManager->getCompactBuffer(frameIndex).getLoadedBytes()),
							0
						);

						VkRenderingAttachmentInfo colorAttachment = attachmentInfo(
							mResourceManager->getColorAttachmentImage(false).img.view,
							mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getColorAttachmentImage(true).img.view,
							getResolveMode(mVulkanCtx->preset.msaa),
							nullptr,
							VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
						);

						VkRenderingAttachmentInfo depthAttachment = depthAttachmentInfo(
							mResourceManager->getDepthImage(false).img.view,
							mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getDepthImage(true).img.view,
							getDepthResolveMode(mVulkanCtx->preset.msaa),
							VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
							false
						);

						std::vector<VkRenderingAttachmentInfo> colorAttachments = { colorAttachment };

						VkRenderingInfo renderInfo = renderingInfo(
							mResourceManager->getColorAttachmentImage(false).img.extent,
							colorAttachments,
							&depthAttachment
						);

						err = mVulkanCtx->profiler.beginStatistics(cmd, "First opaque pass", frameIndex);
						if (err)
							return err;

						vkCmdBeginRendering(cmd, &renderInfo);

						vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

						pushConstants pc{
								.frameIndex = frameIndex,
								.cullingPassFlagBit = FIRST_OPAQUE_PASS_FLAG_BIT,
								.cmdOpaqueBufferIndex = cmdBufferIndex * mCtx->config.inner.graphics.framesInFlight,
								.meshCount = cmdBufferCount,
								.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
								.compactCapacity = mResourceManager->getCompactCapacity(),
								.directionLightsInAScene = mResourceManager->getDirectionLightCount(frameIndex),
								.lightCellSize = uint32_t(mCtx->config.inner.graphics.lightCellSize),
								.lightGridExtent = uint32_t(mCtx->config.inner.graphics.lightGridExtent),
						};

						vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_ALL, 0, sizeof(pushConstants), &pc);

						mResourceManager->bindDescriptorSets(
							cmd,
							VK_PIPELINE_BIND_POINT_GRAPHICS,
							pipelineLayout
						);

						mVulkanCtx->vkCmdDrawMeshTasksIndirectEXT(
							cmd,
							mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
							0,
							1,
							12
						);

						vkCmdEndRendering(cmd);

						mVulkanCtx->profiler.endStatistics(cmd, "First opaque pass", frameIndex);
					}

					// SECOND PASS.
					{
						// Build HZB.					
						mResourceManager->transitionDepthImage(
							cmd,
							VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
							VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
							VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
							VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_READ_BIT
						);

						error err = mCullingPass->buildHZB(cmd, in, frameIndex);
						if (err)
							return err;

						// Wait for HZB to generate.
						for (auto& hzb : mResourceManager->getCurrentFrameHZB())
						{
							pipelineImageBarrier(
								cmd,
								hzb.img.image,
								hzb.img.format,
								VK_IMAGE_LAYOUT_GENERAL,
								VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
								VK_ACCESS_2_SHADER_WRITE_BIT,
								VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
								VK_ACCESS_2_SHADER_READ_BIT
							);
						}

						// Wait on first pass to end it's writes to job buffer.
						pipelineBufferBarier(
							cmd, mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(sizeof(uint32_t)),
							0
						);

						// Dispatch compute call for culling and lod level selection.
						err = mCullingPass->cullMeshes(
							cmd,
							in,
							cullingPass::cullMeshletsParams{
								.cullStage = SECOND_OPAQUE_PASS_FLAG_BIT,
								.opaqueCmdBufferIndex = cmdBufferIndex * mCtx->config.inner.graphics.framesInFlight,
								.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
								.meshCount = cmdBufferCount,
								.compactCapacity = mResourceManager->getCompactCapacity(),
							},
							frameIndex
							);
						if (err)
							return err;

						// Wait for compute call to finish it writes.
						pipelineBufferBarier(
							cmd,
							mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(mResourceManager->getMeshletJobBuffer(frameIndex).getSize()),
							0
						);

						pipelineBufferBarier(
							cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_CLEAR_BIT,
							VK_ACCESS_2_TRANSFER_WRITE_BIT,
							uint32_t(sizeof(uint32_t)),
							0
						);

						vkCmdFillBuffer(cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer, 0, sizeof(uint32_t), 0u);

						pipelineBufferBarier(
							cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_CLEAR_BIT,
							VK_ACCESS_2_TRANSFER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(sizeof(uint32_t)),
							0
						);

						// Dispatch compute call for culling and lod level selection.
						err = mCullingPass->cullMeshlets(
							cmd,
							in,
							cullingPass::cullMeshletsParams{
								.cullStage = SECOND_OPAQUE_PASS_FLAG_BIT,
								.opaqueCmdBufferIndex = cmdBufferIndex * mCtx->config.inner.graphics.framesInFlight,
								.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
								.meshCount = cmdBufferCount,
								.compactCapacity = mResourceManager->getCompactCapacity(),
								.dispatchBuffer = mResourceManager->getMeshletJobBuffer(frameIndex),
							},
							frameIndex
							);
						if (err)
							return err;

						pipelineBufferBarier(
							cmd,
							mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_WRITE_BIT,
							VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT | VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT,
							VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT,
							uint32_t(mResourceManager->getCompactBuffer(frameIndex).getLoadedBytes()),
							0
						);

						// Transition depth after build HZB.
						mResourceManager->transitionDepthImage(
							cmd,
							VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
							VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
							VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
							VK_ACCESS_2_SHADER_READ_BIT,
							VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
							VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT
						);

						VkRenderingAttachmentInfo colorAttachment = attachmentInfo(
							mResourceManager->getColorAttachmentImage(false).img.view,
							mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getColorAttachmentImage(true).img.view,
							getResolveMode(mVulkanCtx->preset.msaa),
							nullptr,
							VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
						);
						VkRenderingAttachmentInfo depthAttachment = depthAttachmentInfo(
							mResourceManager->getDepthImage(false).img.view,
							mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getDepthImage(true).img.view,
							getDepthResolveMode(mVulkanCtx->preset.msaa),
							VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
							false
						);

						std::vector<VkRenderingAttachmentInfo> colorAttachments = { colorAttachment };

						VkRenderingInfo renderInfo = renderingInfo(mResourceManager->getColorAttachmentImage(false).img.extent, colorAttachments, &depthAttachment);

						err = mVulkanCtx->profiler.beginStatistics(cmd, "Second opaque pass", frameIndex);
						if (err)
							return err;

						vkCmdBeginRendering(cmd, &renderInfo);

						vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

						pushConstants pc{
							.frameIndex = frameIndex,
							.cullingPassFlagBit = SECOND_OPAQUE_PASS_FLAG_BIT,
							.cmdOpaqueBufferIndex = cmdBufferIndex * mCtx->config.inner.graphics.framesInFlight,
							.meshCount = cmdBufferCount,
							.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
							.compactCapacity = mResourceManager->getCompactCapacity(),
							.directionLightsInAScene = mResourceManager->getDirectionLightCount(frameIndex),
							.lightCellSize = uint32_t(mCtx->config.inner.graphics.lightCellSize),
							.lightGridExtent = uint32_t(mCtx->config.inner.graphics.lightGridExtent),
						};

						vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_ALL, 0, sizeof(pushConstants), &pc);

						mResourceManager->bindDescriptorSets(
							cmd,
							VK_PIPELINE_BIND_POINT_GRAPHICS,
							pipelineLayout
						);

						mVulkanCtx->vkCmdDrawMeshTasksIndirectEXT(
							cmd,
							mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
							0,
							1,
							12
						);

						vkCmdEndRendering(cmd);

						mVulkanCtx->profiler.endStatistics(cmd, "Second opaque pass", frameIndex);
					}
				}

				cmdBufferIndex++;
			}
		}

		if (cmdBufferIndex != 0)
		{
			// Build HZB.					
			mResourceManager->transitionDepthImage(
				cmd,
				VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
				VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
				VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
				VK_ACCESS_2_SHADER_READ_BIT
			);

			error err = mCullingPass->buildHZB(cmd, in, frameIndex);
			if (err)
				return err;

			// Transition depth after build HZB.
			mResourceManager->transitionDepthImage(
				cmd,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
				VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
				VK_ACCESS_2_SHADER_READ_BIT,
				VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
				VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT
			);

			// Wait for HZB to generate.
			for (auto& hzb : mResourceManager->getCurrentFrameHZB())
			{
				pipelineImageBarrier(
					cmd,
					hzb.img.image,
					hzb.img.format,
					VK_IMAGE_LAYOUT_GENERAL,
					VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
					VK_ACCESS_2_SHADER_WRITE_BIT,
					VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
					VK_ACCESS_2_SHADER_READ_BIT
				);
			}
		}

		return {};
	}

	error meshletPass::accumilationPass(VkCommandBuffer cmd, renderer::renderParams in, uint32_t frameIndex)
	{
		// Add image barier, need to wait for opaque pass to finish for early depth test in accumilation pass.
		pipelineImageBarrier(
			cmd,
			mResourceManager->getDepthImage(false).img.image,
			mResourceManager->getDepthImage(false).img.format,
			VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
			VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
			VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
			VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT
		);

		VkClearValue clear{
			.color = VkClearColorValue{ .float32 = { 0.0f, 0.0f, 0.0f, 0.0f } },
		};

		VkRenderingAttachmentInfo accumAttachment = attachmentInfo(
			mResourceManager->getAccumImage(false).img.view,
			mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getAccumImage(true).img.view,
			getResolveMode(mVulkanCtx->preset.msaa),
			&clear,
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		);

		clear.color = VkClearColorValue{ 1.0f, 0.0f, 0.0f, 1.0f };

		VkRenderingAttachmentInfo revealAttachment = attachmentInfo(
			mResourceManager->getRevealImage(false).img.view,
			mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getRevealImage(true).img.view,
			getResolveMode(mVulkanCtx->preset.msaa),
			&clear,
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		);

		std::vector<VkRenderingAttachmentInfo> colorAttachments = { accumAttachment, revealAttachment };

		VkRenderingAttachmentInfo depthAttachment = depthAttachmentInfo(
			mResourceManager->getDepthImage(false).img.view,
			mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getDepthImage(true).img.view,
			getDepthResolveMode(mVulkanCtx->preset.msaa),
			VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
			false
		);

		VkRenderingInfo renderInfo = renderingInfo(
			mResourceManager->getColorAttachmentImage(false).img.extent,
			colorAttachments,
			&depthAttachment
		);

		auto [pipeline, pipelineLayout] = mAccumilationPipeline.getPipeline();

		VkBuffer cmdBuf = mResourceManager->getAccumilationCmdBuffer().getCmdBuffer(frameIndex).getBuffer().buffer;
		uint32_t cmdBufSize = uint32_t(mResourceManager->getAccumilationCmdBuffer().getCmdBuffer(frameIndex).getLoadedBytes());
		uint32_t cmdBufferCount = uint32_t(cmdBufSize / sizeof(meshShaderCMD));

		// Nothing to render.
		if (cmdBufferCount == 0)
		{
			vkCmdBeginRendering(cmd, &renderInfo);
			vkCmdEndRendering(cmd);

			return {};
		}

		pipelineBufferBarier(
			cmd, mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer,
			VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
			VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT,
			VK_PIPELINE_STAGE_2_CLEAR_BIT,
			VK_ACCESS_2_TRANSFER_WRITE_BIT,
			uint32_t(sizeof(uint32_t)),
			0
		);

		vkCmdFillBuffer(cmd, mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer, 0, sizeof(uint32_t), 0u);

		pipelineBufferBarier(
			cmd, mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer,
			VK_PIPELINE_STAGE_2_CLEAR_BIT,
			VK_ACCESS_2_TRANSFER_WRITE_BIT,
			VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
			VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_SHADER_READ_BIT,
			uint32_t(sizeof(uint32_t)),
			0
		);

		error err = mCullingPass->cullMeshes(
			cmd,
			in,
			cullingPass::cullMeshletsParams{
				.cullStage = ACCUMILATION_PASS_FLAG_BIT,
				.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
				.meshCount = cmdBufferCount,
				.compactCapacity = mResourceManager->getCompactCapacity(),
			},
			frameIndex
			);
		if (err)
			return err;

		// Wait for compute call to finish it writes into job buffer.
		pipelineBufferBarier(
			cmd,
			mResourceManager->getMeshletJobBuffer(frameIndex).getBuffer().buffer,
			VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
			VK_ACCESS_2_SHADER_WRITE_BIT,
			VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
			VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT,
			uint32_t(mResourceManager->getMeshletJobBuffer(frameIndex).getSize()),
			0
		);

		pipelineBufferBarier(
			cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
			VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
			VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT,
			VK_PIPELINE_STAGE_2_CLEAR_BIT,
			VK_ACCESS_2_TRANSFER_WRITE_BIT,
			uint32_t(sizeof(uint32_t)),
			0
		);

		vkCmdFillBuffer(cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer, 0, sizeof(uint32_t), 0u);

		pipelineBufferBarier(
			cmd, mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
			VK_PIPELINE_STAGE_2_CLEAR_BIT,
			VK_ACCESS_2_TRANSFER_WRITE_BIT,
			VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
			VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_SHADER_READ_BIT,
			uint32_t(sizeof(uint32_t)),
			0
		);

		err = mCullingPass->cullMeshlets(
			cmd,
			in,
			cullingPass::cullMeshletsParams{
				.cullStage = ACCUMILATION_PASS_FLAG_BIT,
				.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
				.meshCount = cmdBufferCount,
				.compactCapacity = mResourceManager->getCompactCapacity(),
				.dispatchBuffer = mResourceManager->getMeshletJobBuffer(frameIndex),
			},
			frameIndex
			);
		if (err)
			return err;

		pipelineBufferBarier(
			cmd,
			mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
			VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
			VK_ACCESS_2_SHADER_WRITE_BIT,
			VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT | VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT,
			VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT,
			uint32_t(mResourceManager->getCompactBuffer(frameIndex).getLoadedBytes()),
			0
		);

		vkCmdBeginRendering(cmd, &renderInfo);

		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

		pushConstants pc{
			.frameIndex = frameIndex,
			.cullingPassFlagBit = ACCUMILATION_PASS_FLAG_BIT,
			.meshCount = cmdBufferCount,
			.hzbLength = uint32_t(mResourceManager->getCurrentFrameHZB().size()),
			.compactCapacity = mResourceManager->getCompactCapacity(),
			.directionLightsInAScene = mResourceManager->getDirectionLightCount(frameIndex),
			.lightCellSize = uint32_t(mCtx->config.inner.graphics.lightCellSize),
			.lightGridExtent = uint32_t(mCtx->config.inner.graphics.lightGridExtent),
		};

		vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_ALL, 0, sizeof(pushConstants), &pc);

		mResourceManager->bindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout);

		mVulkanCtx->vkCmdDrawMeshTasksIndirectEXT(
			cmd,
			mResourceManager->getCompactBuffer(frameIndex).getBuffer().buffer,
			0,
			1,
			12
		);

		vkCmdEndRendering(cmd);

		return {};
	}

	error meshletPass::compositePass(VkCommandBuffer cmd, renderer::renderParams in, uint32_t frameIndex)
	{
		// Composite opaque and transperent.
		VkRenderingAttachmentInfo colorAttachment = attachmentInfo(
			mResourceManager->getColorAttachmentImage(false).img.view,
			mVulkanCtx->preset.msaa <= 1 ? nullptr : mResourceManager->getColorAttachmentImage(true).img.view,
			getResolveMode(mVulkanCtx->preset.msaa),
			nullptr,
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		);

		std::vector<VkRenderingAttachmentInfo> colorAttachments = { colorAttachment };

		VkRenderingInfo renderInfo = renderingInfo(
			mResourceManager->getColorAttachmentImage(false).img.extent,
			colorAttachments,
			nullptr
		);

		vkCmdBeginRendering(cmd, &renderInfo);

		auto [pipeline, pipelineLayout] = mCompositePipeline.getPipeline();

		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

		mResourceManager->bindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout);

		mVulkanCtx->vkCmdDrawMeshTasksEXT(cmd, 1, 1, 1);

		vkCmdEndRendering(cmd);

		return {};
	}
}
