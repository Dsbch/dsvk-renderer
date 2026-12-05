#include <pch.h>
#include "submit.h"
#include "helper.h"

namespace engine
{
	error submit::init(std::shared_ptr<context> ctx, VkDevice device, VkQueue queue, uint32_t queueFamily)
	{
		mDevice = device;

		mQueue = queue;
		mQueueFamily = queueFamily;

		mCurrentSignalValue = 0;

		VkCommandPoolCreateInfo cmdPoolInfo = commandPoolCreateInfo(mQueueFamily, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);

		// Create immediate submit stuff.
		VkResult vkres = (vkCreateCommandPool(mDevice, &cmdPoolInfo, nullptr, &mImmediatePool));
		if (vkres != VK_SUCCESS)
			return error{ vkResultToStr(vkres) };

		VkCommandBufferAllocateInfo cmdAllocInfo = commandBufferAllocateInfo(mImmediatePool, 1);

		vkres = (vkAllocateCommandBuffers(mDevice, &cmdAllocInfo, &mImmediateCmd));
		if (vkres != VK_SUCCESS)
			return error{ vkResultToStr(vkres) };

		// Create queue submit sutff.
		vkres = (vkCreateCommandPool(mDevice, &cmdPoolInfo, nullptr, &mQueuePool));
		if (vkres != VK_SUCCESS)
			return error{ vkResultToStr(vkres) };

		cmdAllocInfo = commandBufferAllocateInfo(mQueuePool, 1);

		vkres = (vkAllocateCommandBuffers(mDevice, &cmdAllocInfo, &mCurrentBatch.cmd));
		if (vkres != VK_SUCCESS)
			return error{ vkResultToStr(vkres) };

		VkSemaphoreTypeCreateInfo timelineInfo = timelineSemaphoreCreateInfo(0);
		VkSemaphoreCreateInfo semaphoreInfo = semaphoreCreateInfo(0, &timelineInfo);

		vkres = vkCreateSemaphore(mDevice, &semaphoreInfo, nullptr, &mBatchSema);
		if (vkres != VK_SUCCESS)
			return { vkResultToStr(vkres) };

		// Start cleanup thread.
		mWg.add(1);

		goCatch(
			[this, device]()
			{
				defer(mWg.done());

				VkSemaphoreWaitInfo waitInfo;

				waitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
				waitInfo.pNext = NULL;
				waitInfo.flags = 0;
				waitInfo.semaphoreCount = 1;
				waitInfo.pSemaphores = &mBatchSema;

				while (mRunning || !mInFlightBatches.empty())
				{
					while (true)
					{
						submit::batch b{};

						{
							co::mutex_guard l{ mBatchMu };

							if (mInFlightBatches.empty())
								break;

							b = std::move(mInFlightBatches.back());
							mInFlightBatches.pop_back();
						}

						waitInfo.pValues = &b.waitVal;

						VkResult result = vkWaitSemaphores(device, &waitInfo, UINT64_MAX);
						if (result != VK_SUCCESS)
							LOGERROR("error from cleanUp thread on vkWaitSemaphores: {}", vkResultToStr(result));

						LOGDEBUG("cleanup submit thread batch count {}", b.mCleanUpFunc.size());

						for (auto& f : b.mCleanUpFunc)
							f();

						b.mCleanUpFunc.clear();

						b.started = false;
						b.waitVal = 0;

						{
							std::lock_guard l{ mBatchMu };

							mFreeBatches.push_front(std::move(b));
						}
					}

					co::sleep(10);
				}
			}
		);

		return {};
	}

	void submit::destroy()
	{
		mRunning = false;

		mWg.wait();

		if (!mInFlightBatches.empty())
			LOGERROR("submit::destroy() not empty in flight batch {}", mInFlightBatches.size());

		for (auto& b : mFreeBatches)
			vkFreeCommandBuffers(mDevice, mQueuePool, 1, &b.cmd);

		vkFreeCommandBuffers(mDevice, mQueuePool, 1, &mCurrentBatch.cmd);

		vkFreeCommandBuffers(mDevice, mImmediatePool, 1, &mImmediateCmd);

		vkDestroySemaphore(mDevice, mBatchSema, nullptr);

		if (mQueuePool != VK_NULL_HANDLE)
			vkDestroyCommandPool(mDevice, mQueuePool, nullptr);

		if (mImmediatePool != VK_NULL_HANDLE)
			vkDestroyCommandPool(mDevice, mImmediatePool, nullptr);

		for (auto& f : mCurrentBatch.mCleanUpFunc)
			f();
	}

	error submit::immediate(const std::function<void(VkCommandBuffer cmd)>& function)
	{
		std::lock_guard l{ mImmediateMu };

		VkFence fence;
		VkFenceCreateInfo fenceInfo = fenceCreateInfo(VK_FENCE_CREATE_SIGNALED_BIT);

		VkResult vkres = vkCreateFence(mDevice, &fenceInfo, nullptr, &fence);
		if (vkres != VK_SUCCESS)
			return error{ vkResultToStr(vkres) };

		vkres = vkResetFences(mDevice, 1, &fence);
		if (vkres != VK_SUCCESS)
			return error{ vkResultToStr(vkres) };

		vkres = vkResetCommandBuffer(mImmediateCmd, 0);
		if (vkres != VK_SUCCESS)
			return { vkResultToStr(vkres) };

		VkCommandBufferBeginInfo cmdBeginInfo = commandBufferBeginInfo(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

		vkres = vkBeginCommandBuffer(mImmediateCmd, &cmdBeginInfo);
		if (vkres != VK_SUCCESS)
			return { vkResultToStr(vkres) };

		function(mImmediateCmd);

		vkres = vkEndCommandBuffer(mImmediateCmd);
		if (vkres != VK_SUCCESS)
			return { vkResultToStr(vkres) };

		VkCommandBufferSubmitInfo cmdinfo = commandBufferSubmitInfo(mImmediateCmd);
		VkSubmitInfo2 submit = submitInfo(&cmdinfo);

		{
			std::lock_guard l{ mGraphicsQueueMu };

			vkres = vkQueueSubmit2(mQueue, 1, &submit, fence);
			if (vkres != VK_SUCCESS)
				return { vkResultToStr(vkres) };
		}

		vkres = vkWaitForFences(mDevice, 1, &fence, true, MAXUINT);
		if (vkres != VK_SUCCESS)
			return { vkResultToStr(vkres) };

		vkDestroyFence(mDevice, fence, nullptr);

		return {};
	}

	error submit::queue(const std::function<void(VkCommandBuffer cmd)>& function, const std::function<void()>& cleanUp)
	{
		std::lock_guard l{ mBatchMu };

		if (!mCurrentBatch.started)
		{
			VkCommandBufferBeginInfo cmdBeginInfo = commandBufferBeginInfo(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

			VkResult result = vkBeginCommandBuffer(mCurrentBatch.cmd, &cmdBeginInfo);
			if (result != VK_SUCCESS)
				return { vkResultToStr(result) };

			mCurrentBatch.started = true;

			mCurrentSignalValue++;

			mCurrentBatch.waitVal = mCurrentSignalValue;
		}

		function(mCurrentBatch.cmd);

		if (cleanUp)
			mCurrentBatch.mCleanUpFunc.push_back(cleanUp);

		return {};
	}

	error submit::queue(const std::function<void(VkCommandBuffer cmd)>& function)
	{
		return queue(function, {});
	}

	withError<std::vector<VkSemaphoreSubmitInfo>> submit::submitCurrentBatch()
	{
		std::lock_guard l{ mBatchMu };

		if (mCurrentBatch.started)
		{
			auto semaInfo = std::vector<VkSemaphoreSubmitInfo>{ semaphoreSubmitInfo(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, mBatchSema, mCurrentSignalValue) };
			
			VkResult result = vkEndCommandBuffer(mCurrentBatch.cmd);
			if (result != VK_SUCCESS)
				return { vkResultToStr(result) };

			result = withQueue([&](VkQueue q)
				{
					auto cmdInfo = commandBufferSubmitInfo(mCurrentBatch.cmd);

					auto sInfo = submitInfo(&cmdInfo, semaInfo);

					return vkQueueSubmit2(q, 1, &sInfo, nullptr);
				}
			);
			if (result != VK_SUCCESS)
				return { vkResultToStr(result) };

			mInFlightBatches.push_front(std::move(mCurrentBatch));

			if (mFreeBatches.empty())
			{
				mCurrentBatch = {};

				auto cmdAllocInfo = commandBufferAllocateInfo(mQueuePool, 1);

				auto vkres = (vkAllocateCommandBuffers(mDevice, &cmdAllocInfo, &mCurrentBatch.cmd));
				if (vkres != VK_SUCCESS)
					return error{ vkResultToStr(vkres) };

				mCurrentBatch.waitVal = mCurrentSignalValue;
			}
			else
			{
				mCurrentBatch = std::move(mFreeBatches.back());
				mFreeBatches.pop_back();
			}
		}

		return std::vector<VkSemaphoreSubmitInfo>{ semaphoreSubmitInfo(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, mBatchSema, mCurrentSignalValue) };
	}

	std::pair<VkQueue, uint32_t> submit::getGraphicsQueue() const
	{
		return { mQueue, mQueueFamily };
	}
}
