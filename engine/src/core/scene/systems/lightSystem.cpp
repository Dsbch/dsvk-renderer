#include <pch.h>

#include "lightSystem.h"

#include "core/scene/entity.h"

namespace engine
{
	lightSystem::lightSystem(std::shared_ptr<context> ctx, std::shared_ptr<renderer::renderPackage> renderPackage)
		: coreSystem(ctx, renderPackage)
	{
	}

	error lightSystem::onEvent(std::shared_ptr<registryHandle> registry, std::shared_ptr<baseEvent> e)
	{
		return {};
	}
	error lightSystem::onAttach(std::shared_ptr<registryHandle> registry)
	{
		return {};
	}

	void lightSystem::onDetach(std::shared_ptr<registryHandle> registry)
	{
	}

	error lightSystem::onBeginUpdate(std::shared_ptr<registryHandle> registry)
	{
		return handleNewLights(registry);
	}

	error lightSystem::onUpdate(std::shared_ptr<registryHandle> registry, float deltaTime)
	{
		return handleUpdatedLights(registry);;
	}

	error lightSystem::onEndUpdate(std::shared_ptr<registryHandle> registry)
	{
		return handleDeletedLights(registry);
	}

	error lightSystem::checkError()
	{
		return {};
	}

	error lightSystem::handleNewLights(std::shared_ptr<registryHandle> registry)
	{
		std::vector<entity> newEntites{};
		std::vector<light> newLights{};

		registry->forEach<uidComponent, pointLightComponent, newEntityComponent>(
			entt::exclude<deleteComponent>,
			[&](entt::entity e, uidComponent uid, pointLightComponent l)
			{
				newLights.push_back(l.toLight(uid.uid));

				newEntites.push_back({ mCtx, e, registry });
			}
		);

		registry->forEach<uidComponent, directionLightComponent, newEntityComponent>(
			entt::exclude<deleteComponent>,
			[&](entt::entity e, uidComponent uid, directionLightComponent l)
			{
				newLights.push_back(l.toLight(uid.uid));

				newEntites.push_back({ mCtx, e, registry });
			}
		);

		for (auto& m : newLights)
			mRenderPackage->addLight(m);

		for (auto& e : newEntites)
			e.removeComponent<newEntityComponent>();

		return {};
	}

	error lightSystem::handleDeletedLights(std::shared_ptr<registryHandle> registry)
	{
		std::vector<light> toDestroy;
		std::vector<entt::entity> destroyed;

		registry->forEach<uidComponent, pointLightComponent, deleteComponent>(
			[&](entt::entity e, uidComponent& uid, pointLightComponent& l)
			{
				toDestroy.push_back(l.toLight(uid.uid));

				destroyed.push_back(e);
			}
		);

		registry->forEach<uidComponent, directionLightComponent, deleteComponent>(
			[&](entt::entity e, uidComponent& uid, directionLightComponent& l)
			{
				toDestroy.push_back(l.toLight(uid.uid));

				destroyed.push_back(e);
			}
		);

		for (auto& m : toDestroy)
			mRenderPackage->deleteLight(m);

		for (auto& e : destroyed)
		{
			entity ent{ mCtx, e, registry };

			ent.detroy();
		}

		return {};
	}

	error lightSystem::handleUpdatedLights(std::shared_ptr<registryHandle> registry)
	{
		std::vector<light> toUpdate{};
		std::vector<entity> updatedEntites{};

		registry->forEach<uidComponent, pointLightComponent, updateLightComponent>(
			entt::exclude<deleteComponent>,
			[&](entt::entity e, uidComponent& uid, pointLightComponent& l)
			{
				toUpdate.push_back(l.toLight(uid.uid));

				updatedEntites.push_back({ mCtx, e, registry });
			}
		);

		registry->forEach<uidComponent, directionLightComponent, updateLightComponent>(
			entt::exclude<deleteComponent>,
			[&](entt::entity e, uidComponent& uid, directionLightComponent& l)
			{
				toUpdate.push_back(l.toLight(uid.uid));

				updatedEntites.push_back({ mCtx, e, registry });
			}
		);

		for (auto& m : toUpdate)
			mRenderPackage->updateLight(m);

		for (auto& e : updatedEntites)
			e.removeComponent<updateLightComponent>();

		return {};
	}
}