#include "sandbox.h"
#include <core/scene/components.h>
#include <core/scene/entity.h>

#include <glm/gtx/string_cast.hpp>

namespace sandbox
{
	static constexpr float pointLightIntensity = 10.0f;
	static constexpr float directionLightIntensity = 2.0f;

	static engine::transform generateTransform()
	{
		static float zPos = -1.0f;

		engine::transform result{};

		result.scale = glm::vec3{ 1.0f };
		result.translation = glm::vec3{ 0.0f, 0.0f, zPos };

		zPos -= 2.0f;

		return result;
	}

	sandboxSystem::sandboxSystem(std::shared_ptr<engine::context> ctx)
		: engine::userSystem(ctx)
	{}

	engine::error sandboxSystem::checkError()
	{
		return {};
	}

	engine::error sandboxSystem::onAttach(std::shared_ptr<engine::registryHandle> registry)
	{
#if defined(DIST)
		auto marble = mCtx->mAmanager->loadModelGLTF(
			"../assets/marble.glb",
			mCtx->config.inner.meshlets.maxTriangles,
			mCtx->config.inner.meshlets.maxVert,
			mCtx->config.inner.meshlets.coneWieght,
			mCtx->config.inner.meshlets.errorLevel
		);
		if (!marble)
			return marble.err();

		const glm::vec3 marbleScale{ 3.0f };
		const int       gridCount = 4;
		const float     spacing = 1.0f;
		const glm::vec3 boxCenter{ 0.0f, 0.0f, -10.0f };

		const float halfExtent = (gridCount - 1) * spacing * 0.5f;

		for (int x = 0; x < gridCount; ++x)
		{
			for (int y = 0; y < gridCount; ++y)
			{
				for (int z = 0; z < gridCount; ++z)
				{
					glm::vec3 pos = boxCenter + glm::vec3{
						x * spacing - halfExtent,
						y * spacing - halfExtent,
						z * spacing - halfExtent
					};

					engine::entity e{ mCtx, registry };

					e.addComponent<engine::transformComponent>(pos, marbleScale, glm::quat{});
					e.addComponent<engine::materialComponent>(marble.value()->mat);
					e.addComponent<engine::meshComponent>(marble.value()->meshData, marble.value()->perMeshData);
					e.addComponent<engine::newEntityComponent>();
				}
			}
		}

		const glm::vec3 occluderScale = marbleScale * 2.0f;
		const glm::vec3 occluderPos{ 0.0f, 0.0f, -4.0f };

		engine::entity occluder{ mCtx, registry };

		occluder.addComponent<engine::transformComponent>(occluderPos, occluderScale, glm::quat{});
		occluder.addComponent<engine::materialComponent>(marble.value()->mat);
		occluder.addComponent<engine::meshComponent>(marble.value()->meshData, marble.value()->perMeshData);
		occluder.addComponent<engine::newEntityComponent>();

		auto alphaTest = mCtx->mAmanager->loadModelGLTF(
			"../assets/AlphaBlendModeTest.glb",
			mCtx->config.inner.meshlets.maxTriangles,
			mCtx->config.inner.meshlets.maxVert,
			mCtx->config.inner.meshlets.coneWieght,
			mCtx->config.inner.meshlets.errorLevel
		);
		if (!alphaTest)
			return alphaTest.err();

		engine::entity alphaTestEnt{ mCtx, registry };

		alphaTestEnt.addComponent<engine::transformComponent>(glm::vec3{}, glm::vec3{ 1.0f }, glm::quat{});
		alphaTestEnt.addComponent<engine::materialComponent>(alphaTest.value()->mat);
		alphaTestEnt.addComponent<engine::meshComponent>(alphaTest.value()->meshData, alphaTest.value()->perMeshData);
		alphaTestEnt.addComponent<engine::newEntityComponent>();

		const std::vector<std::pair<glm::vec3, glm::vec4>> lights{
			{ glm::vec3{ 10.0f, 9.0f, 8.0f }, glm::vec4{ 0.0f, 3.0f, -2.0f, 10.0f } },
			{ glm::vec3{ 6.0f, 8.0f, 10.0f }, glm::vec4{ 0.0f, 4.0f, -10.0f, 10.0f } },
			{ glm::vec3{ 10.0f, 2.0f, 2.0f }, glm::vec4{ -4.0f, 0.0f, -10.0f, 8.0f } },
			{ glm::vec3{ 2.0f, 10.0f, 4.0f }, glm::vec4{ 4.0f, 0.0f, -10.0f, 8.0f } },
			{ glm::vec3{ 8.0f, 3.0f, 10.0f }, glm::vec4{ 0.0f, 0.0f, -15.0f, 8.0f } },
		};

		for (const auto& [color, pointLight] : lights)
		{
			engine::entity light{ mCtx, registry };

			light.addComponent<engine::pointLightComponent>(color, pointLight);
			light.addComponent<engine::newEntityComponent>();
		}
#endif // DIST

		return {};
	}

	void sandboxSystem::onDetach(std::shared_ptr<engine::registryHandle> registry)
	{}

	engine::error sandboxSystem::onBeginUpdate(std::shared_ptr<engine::registryHandle> registry)
	{
		return {};
	}

	engine::error sandboxSystem::onEndUpdate(std::shared_ptr<engine::registryHandle> registry)
	{
		return {};
	}

	engine::error sandboxSystem::onUpdate(std::shared_ptr<engine::registryHandle> registry, float deltaTime)
	{
		return {};
	}

	engine::error sandboxSystem::onEvent(std::shared_ptr<engine::registryHandle> registry, std::shared_ptr<engine::baseEvent> e)
	{
		auto keyPressedEvent = tryCastToEventType<engine::keyPressedEvent>(e, engine::eventType::keyPressed);

		if (keyPressedEvent && keyPressedEvent->getKey() == engine::key::m)
			mCtx->mApplicationEventQueue->queueEvent(std::make_shared<engine::toggleCursorEvent>());

		auto keyDown = tryCastToEventType<engine::keyDownEvent>(e, engine::eventType::keyDown);

#if defined(RELEASE) || defined(DEBUG)
		struct modelToLoad
		{
			std::string path;
			bool hasAnimation;
			glm::vec3 scale;
		};

		static const std::map<engine::key, modelToLoad> keysToModels{
			{ engine::key::e, modelToLoad{ .path = "../assets/catapult.glb", .hasAnimation = true, .scale = glm::vec3{ 0.1f } }},
			{ engine::key::k, modelToLoad{ .path = "../assets/black_rat.glb", .hasAnimation = true, .scale = glm::vec3{ 1.0f } }},
			{ engine::key::v, modelToLoad{ .path = "../assets/mira.glb", .hasAnimation = true, .scale = glm::vec3{ 0.1f } }},
			{ engine::key::f, modelToLoad{ .path = "../assets/magnifying_glass.glb", .hasAnimation = false, .scale = glm::vec3{ 1.0f } }},
			{ engine::key::c, modelToLoad{ .path = "../assets/marble.glb", .hasAnimation = false, .scale = glm::vec3{ 1.0f } }},
			{ engine::key::r, modelToLoad{ .path = "../assets/pbr_kabuto_samurai_helmet4k.glb", .hasAnimation = false, .scale = glm::vec3{ 0.001f } }},
			{ engine::key::o, modelToLoad{ .path = "../assets/AlphaBlendModeTest.glb", .hasAnimation = false, .scale = glm::vec3{ 1.0f } }},
			{ engine::key::y, modelToLoad{ .path = "../assets/bistro_outside.glb", .hasAnimation = false, .scale = glm::vec3{ 1.0f } }},
		};
		
		if (keyPressedEvent)
		{
			if (auto model = keysToModels.find(keyPressedEvent->getKey()); model != keysToModels.end())
			{
				auto loadedModel = mCtx->mAmanager->loadModelGLTF(
					model->second.path,
					mCtx->config.inner.meshlets.maxTriangles,
					mCtx->config.inner.meshlets.maxVert,
					mCtx->config.inner.meshlets.coneWieght,
					mCtx->config.inner.meshlets.errorLevel
				);
   				if (!loadedModel)
					return loadedModel.err();

				engine::entity e{ mCtx, registry };

				auto tr = generateTransform();

				// Just actiave first animation.
				if (model->second.hasAnimation)
				{
					e.addComponent<engine::animationComponent>(loadedModel.value()->animAsset);
					e.addComponent<engine::enableAnimationComponent>(0, 1.0f);
				}

				e.addComponent<engine::transformComponent>(tr.translation, model->second.scale, tr.rotation);
				e.addComponent<engine::meshComponent>(loadedModel.value()->meshData, loadedModel.value()->perMeshData);
				e.addComponent<engine::materialComponent>(loadedModel.value()->mat);
				e.addComponent<engine::newEntityComponent>();
			}

			if (keyPressedEvent->getKey() == engine::key::z)
			{
				auto loadedModel = mCtx->mAmanager->loadModelGLTF(
					"../assets/catapult.glb",
					mCtx->config.inner.meshlets.maxTriangles,
					mCtx->config.inner.meshlets.maxVert,
					mCtx->config.inner.meshlets.coneWieght,
					mCtx->config.inner.meshlets.errorLevel
				);
				if (!loadedModel)
					return loadedModel.err();

				// 10^3 = 1K animated models in total.
				const int gridCount = 10;

				// Increase these bounds to spread the models further apart
				const float minExtent = -20.0f;
				const float maxExtent = 20.0f;
				const float extentRange = maxExtent - minExtent;

				glm::vec3 scale = glm::vec3(0.1f);
				glm::vec3 rotation = glm::vec3(0.0f);

				for (int x = 0; x < gridCount; ++x)
				{
					float posX = minExtent + extentRange * (static_cast<float>(x) / static_cast<float>(gridCount - 1));

					for (int y = 0; y < gridCount; ++y)
					{
						float posY = minExtent + extentRange * (static_cast<float>(y) / static_cast<float>(gridCount - 1));

						for (int z = 0; z < gridCount; ++z)
						{
							float posZ = minExtent + extentRange * (static_cast<float>(z) / static_cast<float>(gridCount - 1));

							engine::entity e{ mCtx, registry };

							glm::vec3 translation = glm::vec3(posX, posY, posZ);

							e.addComponent<engine::transformComponent>(translation, scale, rotation);
							e.addComponent<engine::meshComponent>(loadedModel.value()->meshData, loadedModel.value()->perMeshData);
							e.addComponent<engine::materialComponent>(loadedModel.value()->mat);
							e.addComponent<engine::newEntityComponent>();
							e.addComponent<engine::animationComponent>(loadedModel.value()->animAsset);
							e.addComponent<engine::enableAnimationComponent>(0, 1.0f);
						}
					}
				}
			}

			if (keyPressedEvent->getKey() == engine::key::h)
			{
				auto loadedModel = mCtx->mAmanager->loadModelGLTF(
					"../assets/marble.glb",
					mCtx->config.inner.meshlets.maxTriangles,
					mCtx->config.inner.meshlets.maxVert,
					mCtx->config.inner.meshlets.coneWieght,
					mCtx->config.inner.meshlets.errorLevel
				);
				if (!loadedModel)
					return loadedModel.err();

				// 100^3 = 64K models total, ~4 billion triangles (raw) 144fps.
				const int gridCount = 100;

				// Increase these bounds to spread the models further apart
				const float minExtent = -20.0f;
				const float maxExtent = 20.0f;
				const float extentRange = maxExtent - minExtent;

				glm::vec3 scale = glm::vec3(1.0f);
				glm::vec3 rotation = glm::vec3(0.0f);

				for (int x = 0; x < gridCount; ++x)
				{
					float posX = minExtent + extentRange * (static_cast<float>(x) / static_cast<float>(gridCount - 1));

					for (int y = 0; y < gridCount; ++y)
					{
						float posY = minExtent + extentRange * (static_cast<float>(y) / static_cast<float>(gridCount - 1));

						for (int z = 0; z < gridCount; ++z)
						{
							float posZ = minExtent + extentRange * (static_cast<float>(z) / static_cast<float>(gridCount - 1));

							engine::entity e{ mCtx, registry };

							glm::vec3 translation = glm::vec3(posX, posY, posZ);

							e.addComponent<engine::transformComponent>(translation, scale, rotation);
							e.addComponent<engine::meshComponent>(loadedModel.value()->meshData, loadedModel.value()->perMeshData);
							e.addComponent<engine::materialComponent>(loadedModel.value()->mat);
							e.addComponent<engine::newEntityComponent>();
						}
					}
				}
			}

			if (keyPressedEvent->getKey() == engine::key::q)
			{
				entt::entity toDelete{};

				registry->forEach<engine::uidComponent, engine::meshComponent, engine::materialComponent, engine::transformComponent>(
					[&](entt::entity ent, engine::uidComponent& uid, engine::meshComponent& mesh, engine::materialComponent& material, engine::transformComponent& trs)
					{
						toDelete = ent;
					}
				);

				engine::entity entity{ mCtx, toDelete, registry };
				if (entity)
					entity.addOrReplaceComponent<engine::deleteComponent>();
			}

			if (keyPressedEvent->getKey() == engine::key::one)
				spawnRandomPointLight(registry);

			if (keyPressedEvent->getKey() == engine::key::two)
				removeRandomPointLight(registry);

			if (keyPressedEvent->getKey() == engine::key::three)
				recolorRandomPointLight(registry);

			if (keyPressedEvent->getKey() == engine::key::four)
				spawnRandomDirectionLight(registry);

			if (keyPressedEvent->getKey() == engine::key::five)
				removeRandomDirectionLight(registry);

			if (keyPressedEvent->getKey() == engine::key::six)
				updateRandomDirectionLight(registry);

			if (keyPressedEvent->getKey() == engine::key::seven)
				enableNextAnimation(registry);
		}

		if (keyDown)
		{
			if (keyDown->getKey() == engine::key::eight)
				orbitPointLight(registry);

			if (keyDown->getKey() == engine::key::nine)
				rotateDirectionLight(registry);
		}
#endif // RELEASE || DEBUG

		if (keyDown)
		{
			if (keyDown->getKey() == engine::key::t)
			{
				entt::entity toRotate{};
				engine::transformComponent oldTrs{ glm::vec3{}, glm::vec3{}, glm::quat{} };

				registry->forEach<engine::uidComponent, engine::meshComponent, engine::materialComponent, engine::transformComponent>(
					[&](entt::entity ent, engine::uidComponent&, engine::meshComponent&, engine::materialComponent&, engine::transformComponent& trs)
					{
						toRotate = ent;
						oldTrs = trs;
					}
				);

				static float angle = 0.5f;

				engine::entity ent{ mCtx, toRotate, registry };
				if (ent)
				{
					oldTrs.rotation = glm::quat{ cos(glm::radians(angle)), sin(glm::radians(angle)) * glm::vec3{0.0f, 1.0f, 0.0f} };
					ent.addOrReplaceComponent<engine::transformComponent>(oldTrs.translation, oldTrs.scale, oldTrs.rotation);
					ent.addOrReplaceComponent<engine::updateInstanceComponent>();
					angle += 0.5f;
				}
			}
		}

		return {};
	}

	glm::vec3 sandboxSystem::randomLightColor(float intensity)
	{
		std::uniform_real_distribution<float> channel{ 0.0f, 1.0f };

		return glm::vec3{ channel(mRng), channel(mRng), channel(mRng) } * intensity;
	}

	glm::vec3 sandboxSystem::randomLightDirection()
	{
		std::uniform_real_distribution<float> yawDist{ 0.0f, glm::radians(360.0f) };
		std::uniform_real_distribution<float> pitchDist{ glm::radians(20.0f), glm::radians(70.0f) };

		const float yaw = yawDist(mRng);
		const float pitch = pitchDist(mRng);

		return glm::vec3{ std::cos(pitch) * std::cos(yaw), -std::sin(pitch), std::cos(pitch) * std::sin(yaw) };
	}

	template<typename lightComponentType>
	entt::entity sandboxSystem::pickRandomLight(std::shared_ptr<engine::registryHandle> registry)
	{
		std::vector<entt::entity> lights{};

		registry->forEach<lightComponentType>(
			entt::exclude<engine::deleteComponent>,
			[&](entt::entity ent, lightComponentType&)
			{
				lights.push_back(ent);
			}
		);

		if (lights.empty())
			return entt::null;

		std::uniform_int_distribution<size_t> index{ 0, lights.size() - 1 };

		return lights[index(mRng)];
	}

	void sandboxSystem::spawnRandomPointLight(std::shared_ptr<engine::registryHandle> registry)
	{
		glm::vec3 cameraPos{};

		registry->forEach<engine::fpsCameraComponent, engine::activeCameraComponent>(
			[&](entt::entity, engine::fpsCameraComponent& camera)
			{
				cameraPos = camera.camera->getPosition();
			}
		);

		constexpr float spawnBorder = 10.0f;

		std::uniform_real_distribution<float> offset{ -spawnBorder, spawnBorder };

		for (uint32_t i = 0; i < 10; i++)
		{
			glm::vec3 position = cameraPos + glm::vec3{ offset(mRng), offset(mRng), offset(mRng) };

			engine::entity light{ mCtx, registry };

			light.addComponent<engine::pointLightComponent>(randomLightColor(pointLightIntensity), glm::vec4{ position, 10.0f });
			light.addComponent<engine::newEntityComponent>();
		}
	}

	void sandboxSystem::removeRandomPointLight(std::shared_ptr<engine::registryHandle> registry)
	{
		entt::entity toDelete = pickRandomLight<engine::pointLightComponent>(registry);
		if (toDelete == entt::null)
			return;

		if (toDelete == mOrbitLight)
			mOrbitLight = entt::null;

		engine::entity light{ mCtx, toDelete, registry };

		light.addOrReplaceComponent<engine::deleteComponent>();
	}

	void sandboxSystem::recolorRandomPointLight(std::shared_ptr<engine::registryHandle> registry)
	{
		entt::entity ent = pickRandomLight<engine::pointLightComponent>(registry);
		if (ent == entt::null)
			return;

		engine::entity light{ mCtx, ent, registry };

		const glm::vec4 pointLight = light.getComponent<engine::pointLightComponent>().pointLight;

		mOrbitLight = ent;
		mOrbitCenter = glm::vec3{ pointLight } - glm::vec3{ 2.0f, 0.0f, 0.0f };
		mOrbitAngle = 0.0f;

		light.addOrReplaceComponent<engine::pointLightComponent>(randomLightColor(pointLightIntensity), pointLight);
		light.addOrReplaceComponent<engine::updateLightComponent>();
	}

	void sandboxSystem::orbitPointLight(std::shared_ptr<engine::registryHandle> registry)
	{
		if (mOrbitLight == entt::null)
			return;

		engine::entity light{ mCtx, mOrbitLight, registry };

		engine::pointLightComponent* l = light.tryGetComponent<engine::pointLightComponent>();
		if (!l)
		{
			mOrbitLight = entt::null;
			return;
		}

		glm::vec3 color = l->color;
		float radius = l->pointLight.w;

		mOrbitAngle += 0.05f;

		glm::vec3 position = mOrbitCenter + 2.0f * glm::vec3{ std::cos(mOrbitAngle), 0.0f, std::sin(mOrbitAngle) };

		light.addOrReplaceComponent<engine::pointLightComponent>(color, glm::vec4{ position, radius });
		light.addOrReplaceComponent<engine::updateLightComponent>();
	}

	void sandboxSystem::spawnRandomDirectionLight(std::shared_ptr<engine::registryHandle> registry)
	{
		engine::entity light{ mCtx, registry };

		light.addComponent<engine::directionLightComponent>(randomLightColor(directionLightIntensity), randomLightDirection());
		light.addComponent<engine::newEntityComponent>();
	}

	void sandboxSystem::removeRandomDirectionLight(std::shared_ptr<engine::registryHandle> registry)
	{
		entt::entity toDelete = pickRandomLight<engine::directionLightComponent>(registry);
		if (toDelete == entt::null)
			return;

		if (toDelete == mRotateLight)
			mRotateLight = entt::null;

		engine::entity light{ mCtx, toDelete, registry };

		light.addOrReplaceComponent<engine::deleteComponent>();
	}

	void sandboxSystem::updateRandomDirectionLight(std::shared_ptr<engine::registryHandle> registry)
	{
		entt::entity ent = pickRandomLight<engine::directionLightComponent>(registry);
		if (ent == entt::null)
			return;

		mRotateLight = ent;

		engine::entity light{ mCtx, ent, registry };

		light.addOrReplaceComponent<engine::directionLightComponent>(randomLightColor(directionLightIntensity), randomLightDirection());
		light.addOrReplaceComponent<engine::updateLightComponent>();
	}

	void sandboxSystem::rotateDirectionLight(std::shared_ptr<engine::registryHandle> registry)
	{
		if (mRotateLight == entt::null)
			return;

		engine::entity light{ mCtx, mRotateLight, registry };

		engine::directionLightComponent* l = light.tryGetComponent<engine::directionLightComponent>();
		if (!l)
		{
			mRotateLight = entt::null;
			return;
		}

		const float step = 0.05f;
		const float c = std::cos(step);
		const float s = std::sin(step);

		glm::vec3 color = l->color;
		glm::vec3 d = l->direction;

		glm::vec3 direction{ c * d.x - s * d.z, d.y, s * d.x + c * d.z };

		light.addOrReplaceComponent<engine::directionLightComponent>(color, direction);
		light.addOrReplaceComponent<engine::updateLightComponent>();
	}

	void sandboxSystem::enableNextAnimation(std::shared_ptr<engine::registryHandle> registry)
	{
		std::vector<std::pair<entt::entity, std::shared_ptr<std::vector<engine::animationState>>>> animated{};

		registry->forEach<engine::animationComponent>(
			entt::exclude<engine::deleteComponent, engine::enableAnimationComponent>,
			[&](entt::entity ent, engine::animationComponent& anim)
			{
				animated.push_back({ ent, anim.states });
			}
		);

		std::vector<std::pair<entt::entity, uint32_t>> candidates{};

		for (const auto& [ent, states] : animated)
		{
			if (!states)
				continue;

			for (const auto& state : *states)
			{
				if (state.weight <= 0.0f)
				{
					candidates.push_back({ ent, state.animationIndex });
					break;
				}
			}
		}

		if (candidates.empty())
			return;

		std::uniform_int_distribution<size_t> index{ 0, candidates.size() - 1 };

		auto [ent, animationIndex] = candidates[index(mRng)];

		engine::entity model{ mCtx, ent, registry };

		model.addComponent<engine::enableAnimationComponent>(animationIndex, 1.0f);
	}
}