#include <pch.h>

#include "aManager.h"
#include "platform/renderer/renderer.h"
#include "materialProcessor.h"
#include "meshletProcessor.h"

#define CGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <cgltf.h>
#include <stb_image.h>
#include <stb_image_resize2.h>
#include <basisu_transcoder.h>

namespace engine
{
	static std::string openAndRead(const std::string& name)
	{
		std::ifstream f(name, std::ifstream::in);

		std::stringstream s;

		std::string line;
		while (f)
		{
			if (std::getline(f, line))
			{
				s << line << std::endl;
			}
		}

		f.close();

		return s.str();
	}

	static UID key(const std::string& path)
	{
		return xxh3(reinterpret_cast<const uint8_t*>(std::filesystem::canonical(path).string().data()), std::filesystem::canonical(path).string().size());
	}

	withError<std::shared_ptr<const shader>> aManager::loadShader(const std::string& path)
	{
		if (!makeShader)
			return error{ "makeShader wasn't set" };

		{
			co::mutex_guard l{ mShaderMu };
			auto loadRes = mLoadedShaders.get(key(path));
			if (loadRes)
				return loadRes.value();
		}

		std::ifstream file(path, std::ios::ate | std::ios::binary);
		if (!file.is_open())
			return error{ "can't open file {}", path };

		size_t fileSize = (size_t)file.tellg();
		std::vector<uint32_t> buffer(fileSize / sizeof(uint32_t));

		file.seekg(0);
		file.read((char*)buffer.data(), fileSize);
		file.close();

		auto shader = makeShader(buffer);
		if (!shader)
			shader.err();

		{
			co::mutex_guard l{ mShaderMu };
			mLoadedShaders.put(key(path), shader.value());
		}

		return shader.value();
	}

	withError<materialTextures> aManager::loadDetaultMaterial()
	{
		materialTextures result{
			.alphaMode = alphaModeType::opaque,
		};

		materialImages defMat = genDefaultMaterial(1024, 1024, 4);

		auto albedo = loadTexture(defMat.albedo);
		if (!albedo)
			return albedo.err();

		result.albedo = albedo.value();

		auto normal = loadTexture(defMat.normal);
		if (!normal)
			return normal.err();

		result.normal = normal.value();

		auto metallicRoughness = loadTexture(defMat.metallicRoughness);
		if (!metallicRoughness)
			return metallicRoughness.err();

		result.metallicRoughness = metallicRoughness.value();

		return result;
	}

	withError<std::shared_ptr<const texture>> aManager::loadTexture(const image& img)
	{
		if (!makeTexture)
			return error{ "makeTexture wasn't set" };

		{
			co::mutex_guard l{ mShaderMu };
			auto loadRes = mLoadedTextures.get(img.hash());
			if (loadRes)
				return loadRes.value();
		}

		auto texture = makeTexture(img);
		if (!texture)
			return texture.err();

		{
			co::mutex_guard l{ mShaderMu };
			mLoadedTextures.put(img.hash(), texture.value());
		}

		return texture.value();
	}

	withError<std::shared_ptr<const texture>> aManager::loadTexture(const imageWithMipLevels& img)
	{
		if (!makeTextureWithMips)
			return error{ "makeTextureWithMips wasn't set" };

		{
			co::mutex_guard l{ mShaderMu };
			auto loadRes = mLoadedTextures.get(img.hash());
			if (loadRes)
				return loadRes.value();
		}

		auto texture = makeTextureWithMips(img);
		if (!texture)
			return texture.err();

		{
			co::mutex_guard l{ mShaderMu };
			mLoadedTextures.put(img.hash(), texture.value());
		}

		return texture.value();
	}

	void aManager::clearCache()
	{
		co::mutex_guard l1{ mShaderMu };

		mLoadedShaders.clear();
		mLoadedModels.clear();
		mLoadedTextures.clear();
	}

	aManager::aManager()
		: mLoadedModels(1000), mLoadedShaders(1000), mLoadedTextures(2000)
	{
		basist::basisu_transcoder_init();
	}

	void aManager::setMakeShaderFunc(std::function<withError<std::shared_ptr<const shader>>(const std::vector<uint32_t>& src)>&& func)
	{
		makeShader = std::move(func);
	}

	void aManager::setMakeTextureFunc(std::function<withError<std::shared_ptr<const texture>>(const image& img)>&& func)
	{
		makeTexture = std::move(func);
	}

	void aManager::setMakeTextureWithMipsFunc(std::function<withError<std::shared_ptr<const texture>>(const imageWithMipLevels& img)>&& func)
	{
		makeTextureWithMips = std::move(func);
	}

	
	withError<std::shared_ptr<const shader>> aManager::getDefaultVoxelTaskShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkVoxelizationAs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultVoxelMeshShader()
	{

#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkVoxelizationMs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultVoxelPixelShader()
	{

#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkVoxelizationPs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultCompositeTaskShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshCompositeAs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultCompositeMeshShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshCompositeMs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultCompositePixelShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshCompositePs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultAccumilateTaskShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshAccumilationAs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultAccumilateMeshShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshAccumilationMs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}
	  
	withError<std::shared_ptr<const shader>> aManager::getDefaultAccumilatePixelShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshAccumilationPs.spv";

		return loadShader(path);
#endif // VULKAN
		 
		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultTaskShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshAs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultMeshShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshMs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultPixelShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshPs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultLineVertexShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkLineVs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getHzbGenShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkHzbCs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getCullingMeshShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkComputeCullingMesh.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getCullingMeshletShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkComputeCullingMeshlet.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultLinePixelShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkLinePs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultVoxelRayMarchPixelShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshVoxelRayMarchPs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultVoxelRayMarchTaskShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshVoxelRayMarchAs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultVoxelRayMarchMeshShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkMeshVoxelRayMarchMs.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultLightJobGenerationShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkLightJobGeneration.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultCompactActiveLightCellsShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkCompactActiveLightCells.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultCellNodeInitializationShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkCellNodeInitialization.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const shader>> aManager::getDefaultCellNodeFillShader()
	{
#ifdef VULKAN
		const std::string path = "../assets/shaders/vkCompiled/vkLightNodeFill.spv";

		return loadShader(path);
#endif // VULKAN

		return error{ "not implemented" };
	}

	withError<std::shared_ptr<const model>> aManager::loadModelGLTF(
		const std::string& path,
		uint32_t maxTriangles,
		uint32_t maxVertices,
		float coneWieght,
		float errorLevel
	)
	{
		{
			co::mutex_guard l{ mModelMu };

			auto found = mLoadedModels.get(key(path));
			if (found)
				return found.value();
		}

		std::filesystem::path baseDir = std::filesystem::path{ path }.parent_path();

		cgltf_options options{};
		cgltf_data* data = nullptr;

		if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success)
			return error{ "can't open file {}", path };

		if (cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success)
		{
			cgltf_free(data);
			return error{ "cgltf_load_buffers: {}", path };
		}

		LOGDEBUG("Loading model: {}", path.c_str());

		std::shared_ptr<model> result = std::make_shared<model>(model{ .id = genUID() });

		auto meshes = proccessMeshes(data, maxTriangles, maxVertices, coneWieght, errorLevel);
		if (!meshes)
			return meshes.err();

		auto proccessedAnimations = proccessAnimations(data);

		result->animAsset.animationData = proccessedAnimations.animationData;
		result->animAsset.skinData = proccessedAnimations.skinData;
		result->animAsset.jointData = proccessedAnimations.jointData;
		result->animAsset.jointOrder = proccessedAnimations.jointOrder;

		for (int i = 0; i < meshes.value().first.size(); i++)
		{
			if (meshes.value().first[i].weights.size() != 0)
				recalculateMeshletBounds(meshes.value().first[i], meshes.value().second[i], result->animAsset);
		}

		result->meshData = std::make_shared<const std::vector<mesh>>(std::move(meshes.value().first));
		result->perMeshData = std::make_shared<const std::vector<perMeshAttributes>>(std::move(meshes.value().second));

		auto materials = processMaterials(baseDir, data->materials, int(data->materials_count));
		if (!materials)
			return materials.err();

		auto mippedMaterialImages = generateMipLevels(materials.value());
		if (!mippedMaterialImages)
			return mippedMaterialImages.err();

		for (int i = 0; i < mippedMaterialImages.value().size(); i++)
		{
			auto t = mippedMaterialImages.value()[i];

			materialTextures mt{};

			mt.alphaMode = materials.value()[i].alphaMode;

			t.albedo.main = compressTextureBC7(t.albedo.main);

			for (int i = 0; i < t.albedo.mipLevels.size(); i++)
				t.albedo.mipLevels[i] = compressTextureBC7(t.albedo.mipLevels[i]);

			auto albedo = loadTexture(t.albedo);
			if (!albedo)
				return albedo.err();

			mt.albedo = albedo.value();

			t.normal.main = compressTextureBC7(t.normal.main);

			for (int i = 0; i < t.normal.mipLevels.size(); i++)
				t.normal.mipLevels[i] = compressTextureBC7(t.normal.mipLevels[i]);

			t.metallicRoughness.main = compressTextureBC7(t.metallicRoughness.main);

			for (int i = 0; i < t.metallicRoughness.mipLevels.size(); i++)
				t.metallicRoughness.mipLevels[i] = compressTextureBC7(t.metallicRoughness.mipLevels[i]);

			auto normal = loadTexture(t.normal);
			if (!normal)
				return normal.err();

			mt.normal = normal.value();

			auto metallicRoughness = loadTexture(t.metallicRoughness);
			if (!metallicRoughness)
				return metallicRoughness.err();

			mt.metallicRoughness = metallicRoughness.value();

			result->mat.textures.push_back(mt);
		}

		auto pixel = getDefaultPixelShader();
		if (!pixel)
			return pixel.err();

		result->mat.pixelShader = pixel.value();

		cgltf_free(data);

		{
			co::mutex_guard l{ mModelMu };

			mLoadedModels.put(key(path), static_cast<std::shared_ptr<const model>>(result));
		}

		return static_cast<std::shared_ptr<const model>>(result);
	}
}
