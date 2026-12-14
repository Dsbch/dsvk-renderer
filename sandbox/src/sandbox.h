#pragma once

#include <core/scene/systems/system.h>

#include <random>

namespace sandbox
{
	class sandboxSystem : public engine::userSystem
	{
	public:
		sandboxSystem(std::shared_ptr<engine::context> ctx);

		engine::error checkError();
		
		engine::error onAttach(std::shared_ptr<engine::registryHandle> registry);
		void onDetach(std::shared_ptr<engine::registryHandle> registry);
		
		engine::error onEvent(std::shared_ptr<engine::registryHandle> registry, std::shared_ptr<engine::baseEvent> e);
		
		engine::error onBeginUpdate(std::shared_ptr<engine::registryHandle> registry);
		engine::error onUpdate(std::shared_ptr<engine::registryHandle> registry, float deltaTime);
		engine::error onEndUpdate(std::shared_ptr<engine::registryHandle> registry);
	private:
		void spawnRandomPointLight(std::shared_ptr<engine::registryHandle> registry);
		void removeRandomPointLight(std::shared_ptr<engine::registryHandle> registry);
		void recolorRandomPointLight(std::shared_ptr<engine::registryHandle> registry);
		void orbitPointLight(std::shared_ptr<engine::registryHandle> registry);

		void spawnRandomDirectionLight(std::shared_ptr<engine::registryHandle> registry);
		void removeRandomDirectionLight(std::shared_ptr<engine::registryHandle> registry);
		void updateRandomDirectionLight(std::shared_ptr<engine::registryHandle> registry);
		void rotateDirectionLight(std::shared_ptr<engine::registryHandle> registry);

		void enableNextAnimation(std::shared_ptr<engine::registryHandle> registry);

		glm::vec3 randomLightColor(float intensity);
		glm::vec3 randomLightDirection();

		// Random entity with lightComponentType that is not pending deletion, or entt::null.
		template<typename lightComponentType>
		entt::entity pickRandomLight(std::shared_ptr<engine::registryHandle> registry);

		std::mt19937 mRng{ std::random_device{}() };

		entt::entity mOrbitLight = entt::null;
		glm::vec3 mOrbitCenter{};
		float mOrbitAngle = 0.0f;

		entt::entity mRotateLight = entt::null;
	};
}