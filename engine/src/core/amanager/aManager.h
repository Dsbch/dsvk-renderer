#pragma once

#include <pch.h>
#include "base/cache/cache.h"
#include "platform/renderer/vertex.h"

namespace engine
{
	class texture;
	class shader;

	class aManager
	{
	public:
		aManager();

		void setMakeShaderFunc(std::function<withError<std::shared_ptr<const shader>>(const std::vector<uint32_t>& src)>&& func);
		void setMakeTextureFunc(std::function<withError<std::shared_ptr<const texture>>(const image& img)>&& func);
		void setMakeTextureWithMipsFunc(std::function<withError<std::shared_ptr<const texture>>(const imageWithMipLevels& img)>&& func);

		withError<std::shared_ptr<const shader>> getDefaultVoxelTaskShader();
		withError<std::shared_ptr<const shader>> getDefaultVoxelMeshShader();
		withError<std::shared_ptr<const shader>> getDefaultVoxelPixelShader();
		withError<std::shared_ptr<const shader>> getDefaultCompositeTaskShader();
		withError<std::shared_ptr<const shader>> getDefaultCompositeMeshShader();
		withError<std::shared_ptr<const shader>> getDefaultCompositePixelShader();
		withError<std::shared_ptr<const shader>> getDefaultAccumilateTaskShader();
		withError<std::shared_ptr<const shader>> getDefaultAccumilateMeshShader();
		withError<std::shared_ptr<const shader>> getDefaultAccumilatePixelShader();
		withError<std::shared_ptr<const shader>> getDefaultTaskShader();
		withError<std::shared_ptr<const shader>> getDefaultMeshShader();
		withError<std::shared_ptr<const shader>> getDefaultPixelShader();
		withError<std::shared_ptr<const shader>> getDefaultLineVertexShader();
		withError<std::shared_ptr<const shader>> getHzbGenShader();
		withError<std::shared_ptr<const shader>> getCullingMeshShader();
		withError<std::shared_ptr<const shader>> getCullingMeshletShader();
		withError<std::shared_ptr<const shader>> getDefaultLinePixelShader();
		withError<std::shared_ptr<const shader>> getDefaultVoxelRayMarchPixelShader();
		withError<std::shared_ptr<const shader>> getDefaultVoxelRayMarchTaskShader();
		withError<std::shared_ptr<const shader>> getDefaultVoxelRayMarchMeshShader();
		withError<std::shared_ptr<const shader>> getDefaultLightJobGenerationShader();
		withError<std::shared_ptr<const shader>> getDefaultCompactActiveLightCellsShader();
		withError<std::shared_ptr<const shader>> getDefaultCellNodeInitializationShader();
		withError<std::shared_ptr<const shader>> getDefaultCellNodeFillShader();
		
		withError<std::shared_ptr<const shader>> loadShader(const std::string& path);
		withError<materialTextures> loadDetaultMaterial();
		withError<std::shared_ptr<const texture>> loadTexture(const image& img);
		withError<std::shared_ptr<const texture>> loadTexture(const imageWithMipLevels& img);

		void clearCache();

		withError<std::shared_ptr<const model>> loadModelGLTF(
			const std::string& path,
			uint32_t maxTriangles,
			uint32_t maxVertices,
			float coneWieght,
			float errorLevel
		);
	private:
		std::function<withError<std::shared_ptr<const shader>>(const std::vector<uint32_t>& src)> makeShader;
		std::function<withError<std::shared_ptr<const texture>>(const image& img)> makeTexture;
		std::function<withError<std::shared_ptr<const texture>>(const imageWithMipLevels& img)> makeTextureWithMips;

		co::mutex mModelMu;
		co::mutex mShaderMu;
		co::mutex mTexturesMu;
		lruCache<UID, std::shared_ptr<const model>> mLoadedModels;
		lruCache<UID, std::shared_ptr<const shader>> mLoadedShaders;
		lruCache<UID, std::shared_ptr<const texture>> mLoadedTextures;
	};
}