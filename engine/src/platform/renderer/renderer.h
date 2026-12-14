#pragma once

#include <pch.h>
#include <entt/entt.hpp>

#include "base/context/context.h"
#include "platform/window/window.h"

#include "shader.h"
#include "texture.h"
#include "vertex.h"

namespace engine
{
	struct sceneMetrics
	{
		uint32_t maxLodTriangles;
		uint32_t maxLodMeshlets;
		uint32_t entities;
		uint32_t pointLights;
		uint32_t directionLights;
	};

	struct globalMetrics
	{
		float fps;
		float deltaTime;
	};

	struct profilingInfo
	{
		std::set<UID> inScene;

		sceneMetrics sceneInfo;
		globalMetrics globalInfo;
		std::map<std::string, float> passInfo;

		std::map<std::string, uint64_t> fragmentInvocations;
		uint64_t fullScreenShadedSamples = 0;
	};

	struct graphicsPreset
	{
		uint32_t msaa;
		uint32_t anisotropicFiltering;
	};

	class renderer
	{
	public:
		struct renderParams
		{
			glm::mat4 debugCameraView;
			glm::mat4 debugCameraProjection;
			uint32_t useDebugCamera;
			glm::vec3 cameraPos;
			glm::vec3 cameraFront;
			glm::vec3 cameraUp;
			glm::mat4 view;
			glm::mat4 projection;
			frustum cameraFrustum;
			uint32_t width;
			uint32_t height;
			float verticalFov;
			float horizontalFov;
			float nearPlane;
			float farPlane;
		};

		struct sceneModelState
		{
			std::set<model> addedEntities;
			std::set<model> deletedEntities;
			std::set<model> updateInstanceAttributes;
			std::unordered_map<UID, std::vector<glm::mat4>> updateAnimations;
		};

		struct sceneLightState
		{
			std::set<light> addedLights;
			std::set<light> deletedLights;
			std::set<light> updateLights;
		};

		struct renderPackage
		{
		public:
			renderPackage(uint32_t framesInFlight);
			void setRenderParams(renderParams params);
			void addEntity(const model& m);
			void deleteEntity(const model& m);
			void updateInstanceAttributes(const model& m);
			void updateAnimations(const std::pair<UID, std::vector<glm::mat4>>& toUpd);
			void swapSceneState();

			void addLight(const light& m);
			void deleteLight(const light& m);
			void updateLight(const light& m);

			sceneLightState getLightStateToRender(uint32_t frame);
			sceneModelState getModelStateToRender(uint32_t frame);
			renderParams getRenderParams();
		private:
			co::mutex mMu;
			renderParams mRenderCallParams;
			std::vector<sceneModelState> mCurrentSceneModelState;
			std::vector<sceneLightState> mCurrentSceneLightState;
		};

		renderer(std::shared_ptr<context> ctx, std::shared_ptr<window> window) : 
			mCtx(ctx), 
			mPreset(), 
			mWindow(window), 
			mPackage(std::make_shared<renderPackage>(ctx->config.inner.graphics.framesInFlight)), 
			mErr() 
		{};
		virtual ~renderer() = default;
		virtual std::string getVersion() const = 0;
		virtual std::string getGpuName() const = 0;
		virtual error checkError() const = 0;
	
		virtual error render() = 0;

		virtual withError<std::shared_ptr<const shader>> makeShader(const std::vector<uint32_t>& src) = 0;
		virtual withError<std::shared_ptr<const texture>> makeTexture(const image& img) = 0;
		virtual withError<std::shared_ptr<const texture>> makeTextureWithMips(const imageWithMipLevels& img) = 0;

		std::shared_ptr<renderPackage> getRenderPackage() const;
	protected:
		error mErr;
		graphicsPreset mPreset;
		std::shared_ptr<context> mCtx;
		std::shared_ptr<window> mWindow;

		std::shared_ptr<renderPackage> mPackage;
	};

	std::shared_ptr<renderer> makeRenderer(std::shared_ptr<context> ctx, std::shared_ptr<window> window);
}
