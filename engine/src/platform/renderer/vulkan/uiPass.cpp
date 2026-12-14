#include <pch.h>

#include "uiPass.h"

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>

namespace engine
{
	error uiPass::init(std::shared_ptr<context> ctx, std::shared_ptr<vulkanContext> vulkanCtx, std::shared_ptr<resourceManager> resourceManager, GLFWwindow* wnd)
	{
		mCtx = ctx;
		mVulkanCtx = vulkanCtx;
		mResourceManager = resourceManager;
		mGlobalOffset = 0;

		auto logResult = [](VkResult err)
			{
				if (err != VK_SUCCESS)
					LOGERROR("[IMGUI] {}", vkResultToStr(err));
			};

		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

		auto colorAttachmentFormat = mResourceManager->getColorAttachmentImage(false).img.format;

		// Setup Platform/Renderer backends
		ImGui_ImplGlfw_InitForVulkan(wnd, true);          // Second param install_callback=true will install GLFW callbacks and chain to existing ones.

		ImGui_ImplVulkan_InitInfo initInfo = {};
		initInfo.Instance = mVulkanCtx->instance;
		initInfo.PhysicalDevice = mVulkanCtx->physicalDevice;
		initInfo.Device = mVulkanCtx->device;
		initInfo.QueueFamily = mVulkanCtx->iSubmit.getGraphicsQueue().second;
		initInfo.Queue = mVulkanCtx->iSubmit.getGraphicsQueue().first;
		initInfo.DescriptorPoolSize = 100;
		initInfo.MinImageCount = ctx->config.inner.graphics.framesInFlight;
		initInfo.ImageCount = ctx->config.inner.graphics.framesInFlight;
		initInfo.PipelineInfoMain.Subpass = 0;
		initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
		initInfo.PipelineInfoMain.PipelineRenderingCreateInfo = {
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
			.colorAttachmentCount = 1,
			.pColorAttachmentFormats = &colorAttachmentFormat
		};
		initInfo.CheckVkResultFn = logResult;
		initInfo.UseDynamicRendering = true;

		bool result = ImGui_ImplVulkan_Init(&initInfo);
		if (!result)
			return error{ "can't init UI" };

		updateViewPortDependantDescriptors();

		return error();
	}

	error uiPass::destroy()
	{
		for (auto& ds : mImGuiDescroptorSets)
			ImGui_ImplVulkan_RemoveTexture(ds);

		if (mVulkanCtx->device)
		{
			ImGui_ImplVulkan_Shutdown();
			ImGui_ImplGlfw_Shutdown();
			ImGui::DestroyContext();
		}

		return {};
	}

	error uiPass::drawUI(VkCommandBuffer cmd, const profilingInfo& profInfo)
	{
		// Imgui can't work with msaa color attachments.
		VkRenderingAttachmentInfo colorAttachment = attachmentInfo(
			mResourceManager->getColorAttachmentImage(mVulkanCtx->preset.msaa > 1).img.view,
			nullptr, 
			VK_RESOLVE_MODE_NONE, 
			nullptr, 
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		);

		std::vector<VkRenderingAttachmentInfo> colorAttachments = { colorAttachment };

		VkRenderingInfo renderInfo = renderingInfo(mResourceManager->getColorAttachmentImage(false).img.extent, colorAttachments, nullptr);

		vkCmdBeginRendering(cmd, &renderInfo);

		ImGui_ImplVulkan_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

		// Add calls to imgui here.
		renderProfilingInfo(profInfo);

		renderAccumAndRevealImages();

		renderHzbImages();

		ImGui::Render();

		ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);

		vkCmdEndRendering(cmd);

		return {};
	}

	void uiPass::updateViewPortDependantDescriptors()
	{
		for (auto& ds : mImGuiDescroptorSets)
			ImGui_ImplVulkan_RemoveTexture(ds);

		mImGuiDescroptorSets.clear();

		VkDescriptorSet depthDescriptorSet = ImGui_ImplVulkan_AddTexture(
			mResourceManager->getSampler(),
			mResourceManager->getAccumImage(mVulkanCtx->preset.msaa > 1).img.view,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
		);

		mImGuiDescroptorSets.push_back(depthDescriptorSet);

		depthDescriptorSet = ImGui_ImplVulkan_AddTexture(
			mResourceManager->getSampler(),
			mResourceManager->getRevealImage(mVulkanCtx->preset.msaa > 1).img.view,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
		);

		mImGuiDescroptorSets.push_back(depthDescriptorSet);

		depthDescriptorSet = ImGui_ImplVulkan_AddTexture(
			mResourceManager->getSampler(),
			mResourceManager->getDepthImage(mVulkanCtx->preset.msaa > 1).img.view,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
		);

		mImGuiDescroptorSets.push_back(depthDescriptorSet);

		std::span<vulkanImage> hzbBuf = mResourceManager->getCurrentFrameHZB();

		for (auto& h : hzbBuf)
		{
			depthDescriptorSet = ImGui_ImplVulkan_AddTexture(
				mResourceManager->getSampler(),
				h.img.view,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			);

			mImGuiDescroptorSets.push_back(depthDescriptorSet);
		}
	}

	void uiPass::renderProfilingInfo(const profilingInfo& profInfo)
	{
		// Style
		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.08f, 0.08f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.04f, 0.04f, 0.04f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_PlotLines, ImVec4(1.0f, 0.6f, 0.0f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_PlotLinesHovered, ImVec4(1.0f, 0.8f, 0.0f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 4));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);

		char title[64];
		snprintf(title, sizeof(title), "Profiler [%.2f fps]###profiler", profInfo.globalInfo.fps);

		ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Once);
		ImGui::SetNextWindowSize(ImVec2(550, 360), ImGuiCond_Once);

		ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoScrollbar);

		// 1.FPS.
		{
			static float fpsHistory[128] = {};
			static int offset = 0;
			static auto lastUpdate = std::chrono::steady_clock::now();

			auto now = std::chrono::steady_clock::now();
			if (std::chrono::duration<float, std::milli>(now - lastUpdate).count() >= 60.0f)
			{
				fpsHistory[offset] = profInfo.globalInfo.fps;
				offset = (offset + 1) % 128;
				lastUpdate = now;
			}

			char overlay[128];
			snprintf(overlay, sizeof(overlay), "%.2f fps | %.2f ms | dt: %.4f ms",
				profInfo.globalInfo.fps, 1000.0f / profInfo.globalInfo.fps, profInfo.globalInfo.deltaTime);

			ImGui::PlotLines("##fps", fpsHistory, 128, offset, overlay, 0.0f, 200.0f, ImVec2(0, 80));
			ImGui::Separator();
		}

		// 2. Render passes.
		{
			mGlobalOffset = (mGlobalOffset + 1) % 128;

			for (auto& [name, h] : mPassHistories)
				h.history[mGlobalOffset] = 0.0f;

			for (auto const& [name, ms] : profInfo.passInfo)
			{
				if (mPassHistories.find(name) == mPassHistories.end())
					mPassHistories[name] = { {}, 0.0f, IM_COL32(rand() % 200 + 55, rand() % 200 + 55, rand() % 200 + 55, 255) };

				if (std::isnan(ms))
					continue;

				auto& h = mPassHistories[name];
				h.history[mGlobalOffset] = ms;
				h.lastValidMs = ms;
			}

			float maxMs = 1.0f;
			for (int f = 0; f < 128; f++)
			{
				float total = 0.0f;
				for (auto const& [name, h] : mPassHistories) total += h.history[f];
				maxMs = std::max(maxMs, total);
			}

			maxMs = std::max(maxMs, 1.0f);

			static float smoothMax = 1.0f;
			smoothMax += (maxMs - smoothMax) * 0.05f;

			// 2.2 Rendering.
			float graphHeight = 100.0f;
			ImGui::BeginChild("ProfilerGraphArea", ImVec2(0, graphHeight), false, ImGuiWindowFlags_NoScrollbar);

			float legendWidth = 270.0f;
			float availableWidth = ImGui::GetContentRegionAvail().x;
			float graphWidth = std::max(50.0f, availableWidth - legendWidth - 10.0f);

			ImVec2 graphPos = ImGui::GetCursorScreenPos();
			ImGui::InvisibleButton("##graph", ImVec2(graphWidth, graphHeight));

			ImDrawList* drawList = ImGui::GetWindowDrawList();

			// Draw background.
			drawList->AddRectFilled(graphPos, ImVec2(graphPos.x + graphWidth, graphPos.y + graphHeight), IM_COL32(15, 15, 15, 255), 4.0f);

			char scaleLabel[32];
			snprintf(scaleLabel, sizeof(scaleLabel), "%.2f ms", smoothMax);
			drawList->AddText(
				ImVec2(graphPos.x + 4, graphPos.y + 2),
				IM_COL32(200, 200, 200, 255),
				scaleLabel
			);

			// Render segments.
			float barWidth = graphWidth / 128.0f;
			for (int f = 0; f < 128; f++)
			{
				float y = graphPos.y + graphHeight;

				int idx = (mGlobalOffset + 1 + f) % 128;

				for (auto const& [name, h] : mPassHistories)
				{
					float h_val = std::min((h.history[idx] / smoothMax) * graphHeight, y - graphPos.y);

					float x1 = graphPos.x + f * barWidth;
					float x2 = graphPos.x + (f + 1) * barWidth - 1.0f;

					if (h_val > 0.0f)
					{
						drawList->AddRectFilled(ImVec2(x1, y - h_val), ImVec2(x2, y), h.color);
						y -= h_val;
					}
				}
			}

			// 2.3. Render Legend.
			ImGui::SameLine();
			ImGui::BeginGroup();
			for (auto const& [name, h] : mPassHistories)
			{
				ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(h.color), "%.2fms", h.lastValidMs);
				ImGui::SameLine();
				ImGui::TextUnformatted(name.c_str());
			}
			ImGui::EndGroup();

			ImGui::EndChild();
		}

		// Statistic data.
		{
			uint64_t totalInvocations = 0;

			for (auto const& [name, invocations] : profInfo.fragmentInvocations)
			{
				totalInvocations += invocations;

				double overdraw = profInfo.fullScreenShadedSamples > 0 ? double(invocations) / double(profInfo.fullScreenShadedSamples) : 0.0;

				ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%-18s", name.c_str());
				ImGui::SameLine();
				ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%12llu PS runs  %.2fx screen", (unsigned long long)invocations, overdraw);
			}

			if (!profInfo.fragmentInvocations.empty())
			{
				double totalOverdraw = profInfo.fullScreenShadedSamples > 0 ? double(totalInvocations) / double(profInfo.fullScreenShadedSamples) : 0.0;

				ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%-18s", "Total");
				ImGui::SameLine();
				ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.0f, 1.0f), "%12llu PS runs  %.2fx screen", (unsigned long long)totalInvocations, totalOverdraw);
			}

			ImGui::Separator();
		}

		// Scene metrics.
		{
			auto formatNumber = [](uint32_t n, char* buf, size_t bufSize) {
				char tmp[32];
				snprintf(tmp, sizeof(tmp), "%u", n);
				int len = (int)strlen(tmp);
				int commas = (len - 1) / 3;
				int outLen = len + commas;
				buf[outLen] = '\0';
				int i = len - 1;
				int j = outLen - 1;
				int count = 0;
				while (i >= 0) {
					if (count > 0 && count % 3 == 0)
						buf[j--] = ',';
					buf[j--] = tmp[i--];
					count++;
				}
				};

			char entitiesBuf[32], trianglesBuf[32], meshletsBuf[32], pointLightsBuf[32], directionLightsBuf[32];
			formatNumber(profInfo.sceneInfo.entities, entitiesBuf, sizeof(entitiesBuf));
			formatNumber(profInfo.sceneInfo.maxLodTriangles, trianglesBuf, sizeof(trianglesBuf));
			formatNumber(profInfo.sceneInfo.maxLodMeshlets, meshletsBuf, sizeof(meshletsBuf));
			formatNumber(profInfo.sceneInfo.pointLights, pointLightsBuf, sizeof(pointLightsBuf));
			formatNumber(profInfo.sceneInfo.directionLights, directionLightsBuf, sizeof(directionLightsBuf));

			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Entities  ");
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", entitiesBuf);

			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Triangles ");
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", trianglesBuf);

			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Meshlets  ");
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", meshletsBuf);

			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Point lights  ");
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", pointLightsBuf);

			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Direction lights  ");
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", directionLightsBuf);

			ImGui::Separator();
		}

		ImGui::End();

		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor(4);
	}

	void uiPass::renderAccumAndRevealImages()
	{
		// Style
		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.08f, 0.08f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.04f, 0.04f, 0.04f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_PlotLines, ImVec4(1.0f, 0.6f, 0.0f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_PlotLinesHovered, ImVec4(1.0f, 0.8f, 0.0f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 4));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);

		char title[64];
		snprintf(title, sizeof(title), "Color/depth attachments");

		ImGui::SetNextWindowPos(ImVec2(0, 360), ImGuiCond_Once);
		ImGui::SetNextWindowSize(ImVec2(550, 300), ImGuiCond_Once);

		ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoScrollbar);

		float padding = ImGui::GetStyle().ItemSpacing.x;
		float imageWidth = (ImGui::GetContentRegionAvail().x - padding * 2.0f) / 3.0f;

		float textOverhead = ImGui::GetTextLineHeightWithSpacing();
		float imageHeight = ImGui::GetContentRegionAvail().y - textOverhead;

		if (imageHeight < 10.0f) imageHeight = 10.0f;

		ImVec2 imageSize = ImVec2(imageWidth, imageHeight);

		ImGui::BeginGroup();
		ImGui::Text("Accumulation image");
		ImGui::Image(
			(ImTextureID)mImGuiDescroptorSets[0],
			imageSize
		);
		ImGui::EndGroup();

		ImGui::SameLine();

		ImGui::BeginGroup();
		ImGui::Text("Reveal image");
		ImGui::Image(
			(ImTextureID)mImGuiDescroptorSets[1],
			imageSize
		);
		ImGui::EndGroup();

		ImGui::SameLine();

		ImGui::BeginGroup();
		ImGui::Text("Depth image");
		ImGui::Image(
			(ImTextureID)mImGuiDescroptorSets[2],
			imageSize
		);
		ImGui::EndGroup();

		ImGui::SameLine();

		ImGui::End();

		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor(4);
	}

	void uiPass::renderHzbImages()
	{
		const size_t baseAttachmentCount = 3;
		if (mImGuiDescroptorSets.size() <= baseAttachmentCount)
			return;

		size_t hzbMipCount = mImGuiDescroptorSets.size() - baseAttachmentCount;

		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.08f, 0.08f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, 6));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);

		ImGui::SetNextWindowPos(ImVec2(0, 660), ImGuiCond_Once);
		ImGui::SetNextWindowSize(ImVec2(550, 300), ImGuiCond_Once);

		ImGui::Begin("HZB chain", nullptr, ImGuiWindowFlags_HorizontalScrollbar);

		float itemSpacing = ImGui::GetStyle().ItemSpacing.x;
		float textOverhead = ImGui::GetTextLineHeightWithSpacing();

		float imageHeight = ImGui::GetContentRegionAvail().y - textOverhead - ImGui::GetStyle().ScrollbarSize;
		if (imageHeight < 10.0f) imageHeight = 10.0f;

		ImVec2 baseImageSize = ImVec2(imageHeight, imageHeight);

		for (size_t i = 0; i < hzbMipCount; ++i)
		{
			size_t descriptorIndex = baseAttachmentCount + i;

			ImGui::BeginGroup();

			ImGui::Text("Mip %d", static_cast<int>(i));

			ImGui::Image(
				(ImTextureID)mImGuiDescroptorSets[descriptorIndex],
				baseImageSize
			);

			ImGui::EndGroup();

			if (i < hzbMipCount - 1)
				ImGui::SameLine();
		}

		ImGui::End();

		ImGui::PopStyleVar(3);
		ImGui::PopStyleColor(1);
	}
}