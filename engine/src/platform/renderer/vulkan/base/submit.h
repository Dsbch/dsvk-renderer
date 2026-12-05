#pragma once

#include <pch.h>

#include <VkBootstrap.h>
#include "base/context/context.h"

namespace engine
{
	// Submit owns graphics queue.
	struct submit
	{
	public:
		submit(const submit&) = delete;

		submit() 
			:
			mDevice(VK_NULL_HANDLE),
			mQueue(VK_NULL_HANDLE),
			mImmediatePool(VK_NULL_HANDLE),
			mQueuePool(VK_NULL_HANDLE),
			mImmediateCmd(VK_NULL_HANDLE),
			mQueueFamily(0),
			mRunning(true)
		{}

		error init(std::shared_ptr<context> ctx, VkDevice mDevice, VkQueue queue, uint32_t queueFamily);
		void destroy();

		error immediate(const std::function<void(VkCommandBuffer cmd)>& function);

		error queue(const std::function<void(VkCommandBuffer cmd)>& function,const  std::function<void()>& cleanUp);
		error queue(const std::function<void(VkCommandBuffer cmd)>& function);
		withError<std::vector<VkSemaphoreSubmitInfo>> submitCurrentBatch();

		template<class F>
		auto withQueue(F&& f);

		std::pair<VkQueue, uint32_t> getGraphicsQueue() const;
	private:
		struct batch
		{
			VkCommandBuffer cmd = VK_NULL_HANDLE;
			uint64_t waitVal = 0;
			std::vector<std::function<void()>> mCleanUpFunc;
			bool started = false;
		};

		co::wait_group mWg;
		std::atomic<bool> mRunning;

		// Graphics queue.
		co::mutex mGraphicsQueueMu;
		VkDevice mDevice;
		VkQueue mQueue;
		uint32_t mQueueFamily;
		VkCommandPool mQueuePool;
		VkCommandPool mImmediatePool;

		// Mutex and CMD for immediate submits.
		co::mutex mImmediateMu;
		VkCommandBuffer mImmediateCmd;
		
		co::mutex mBatchMu;
		VkSemaphore mBatchSema;
		uint64_t mCurrentSignalValue;
		batch mCurrentBatch;
		std::deque<batch> mFreeBatches;
		std::deque<batch> mInFlightBatches;
	};


	template<class F>
	inline auto submit::withQueue(F&& f)
	{
		std::lock_guard l{ mGraphicsQueueMu };
		return f(mQueue);
	}
}