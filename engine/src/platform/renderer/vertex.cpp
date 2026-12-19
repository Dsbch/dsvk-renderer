#include "pch.h"
#include "vertex.h"

namespace engine
{
	bool hasFlag(uint32_t mask, uint32_t flag)
	{
		return (mask & flag) != 0;
	}

	glm::mat4 toMat4(const transform& trs)
	{
		return glm::translate(glm::mat4(1.0f), trs.translation)
			* glm::mat4_cast(trs.rotation)
			* glm::scale(glm::mat4(1.0f), trs.scale);
	}

	uint32_t packUint16Uint16(uint32_t x, uint32_t y)
	{
		return (x & 0xFFFF) | (y << 16);
	}

	inline uint32_t packUint24Uint8(uint32_t value, uint8_t b)
	{
		return (value & 0xFFFFFF) | (uint32_t(b) << 24);
	}

	void playActiveAnimations(float deltaTime, animationAsset animAsset, std::vector<animationState>& states, std::vector<glm::mat4>& out)
	{
		std::vector<transform> localPose{};
		std::vector<glm::mat4> globalPose{};
		std::vector<transform> currentAnimationPose{};

		localPose.resize(animAsset.jointData->size());
		globalPose.resize(animAsset.jointData->size());

		for (uint32_t i = 0; i < animAsset.jointData->size(); i++)
			localPose[i] = animAsset.jointData->operator[](i).restPose;

		currentAnimationPose.resize(animAsset.jointData->size());

		// Sum weight for each joints, x - scale, y - translation, z - rotation.
		std::vector<glm::vec3> jointWeights{};
		jointWeights.resize(animAsset.jointData->size());

		for (auto& state : states)
		{
			// Animation disabled.
			if (state.weight <= 0.0f)
				continue;

			auto& anim = animAsset.animationData->operator[](state.animationIndex);

			state.time += deltaTime;

			if (state.time >= anim.duration)
				state.time = std::fmod(state.time, anim.duration);

			for (uint32_t i = 0; i < animAsset.jointData->size(); i++)
				currentAnimationPose[i] = animAsset.jointData->operator[](i).restPose;

			anim.sample(state.time, currentAnimationPose);

			for (auto& ch : anim.channels)
			{
				if (ch.timestamps->empty())
					continue;

				switch (ch.aType)
				{
					case animationType::sc:
					{
						jointWeights[ch.jointIndex].x += state.weight;

						localPose[ch.jointIndex].scale = glm::mix(localPose[ch.jointIndex].scale, currentAnimationPose[ch.jointIndex].scale, state.weight / jointWeights[ch.jointIndex].x);
						break;
					}
					case animationType::tr:
					{
						jointWeights[ch.jointIndex].y += state.weight;

						localPose[ch.jointIndex].translation = glm::mix(localPose[ch.jointIndex].translation, currentAnimationPose[ch.jointIndex].translation, state.weight / jointWeights[ch.jointIndex].y);
						break;
					}
					case animationType::rt:
					{
						jointWeights[ch.jointIndex].z += state.weight;
						
						localPose[ch.jointIndex].rotation = glm::slerp(localPose[ch.jointIndex].rotation, currentAnimationPose[ch.jointIndex].rotation, state.weight / jointWeights[ch.jointIndex].z);
						break;
					}
				}
			}
		}

		for (auto i : *animAsset.jointOrder.get())
		{
			const joint& j = animAsset.jointData->operator[](i);

			if (j.parentIdx != -1)
				globalPose[i] = globalPose[j.parentIdx] * toMat4(localPose[i]);
			else
				globalPose[i] = toMat4(localPose[i]);
		}

		out.clear();

		for (auto& sk : *animAsset.skinData.get())
		{
			auto skinJointSize = sk.skinJoints.size();

			out.resize(out.size() + skinJointSize);

			sk.calculateJointMatrices(globalPose, out, uint32_t(out.size() - skinJointSize));
		}
	}

	UID mesh::hash() const
	{
		if (hashVal != 0)
			return hashVal;

		UID posHash = xxh3(reinterpret_cast<const uint8_t*>(positions.data()), positions.size() * sizeof(glm::vec4) / sizeof(uint8_t));
		UID normalHash = xxh3(reinterpret_cast<const uint8_t*>(normal.data()), normal.size() * sizeof(glm::vec4) / sizeof(uint8_t));
		UID tangentHash = xxh3(reinterpret_cast<const uint8_t*>(tangent.data()), tangent.size() * sizeof(glm::vec4) / sizeof(uint8_t));
		UID jointsIndicesHash = xxh3(reinterpret_cast<const uint8_t*>(jointIndices.data()), jointIndices.size() * sizeof(glm::uvec4) / sizeof(uint8_t));
		UID weightsHash = xxh3(reinterpret_cast<const uint8_t*>(weights.data()), weights.size() * sizeof(glm::vec4) / sizeof(uint8_t));

		UID vertexHash = mergeXXH3({ posHash, normalHash, tangentHash, jointsIndicesHash, weightsHash });

		UID indexHash = xxh3(reinterpret_cast<const uint8_t*>(indices.data.data()), indices.data.size() * sizeof(uint32_t) / sizeof(uint8_t));

		UID primitiveHash = xxh3(reinterpret_cast<const uint8_t*>(primitives.data.data()), primitives.data.size() * sizeof(uint32_t) / sizeof(uint8_t));

		UID meshletHash = xxh3(reinterpret_cast<const uint8_t*>(meshlets.data.data()), meshlets.data.size() * sizeof(meshletData) / sizeof(uint8_t));

		hashVal = mergeXXH3({ vertexHash, meshletHash, indexHash, primitiveHash });

		return hashVal;
	}

	UID materials::hash() const
	{
		if (hashVal != 0)
			return hashVal;

		std::vector<UID> crcVals;
		for (const auto& t : textures)
		{
			crcVals.push_back(t.albedo->hash());
			crcVals.push_back(t.normal->hash());
			crcVals.push_back(t.metallicRoughness->hash());
		}

		hashVal = mergeXXH3(crcVals);

		return hashVal;
	}

	bool materials::hasBlendMaterials() const
	{
		for (auto& matText : textures)
			if (matText.alphaMode == alphaModeType::blend)
				return true;

		return false;
	}

	aabb model::calculateWorldSpaceAABB() const
	{
		auto maxScale = [](const glm::mat4x4& mat) -> float
			{
				glm::vec3 basisX = mat * glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
				glm::vec3 basisY = mat * glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);
				glm::vec3 basisZ = mat * glm::vec4(0.0f, 0.0f, 1.0f, 0.0f);

				return std::max(glm::length(basisX), std::max(glm::length(basisY), glm::length(basisZ)));
			};

		aabb result{
			.min = glm::vec3{std::numeric_limits<float>::max()},
			.max = glm::vec3{std::numeric_limits<float>::lowest()},
		};

		for (auto& pm : *perMeshData.get())
		{
			glm::vec3 sphereCenter{ pm.bsCenter };
			float sphereRadius{ pm.bsRadius };

			sphereCenter = glm::vec4{ sphereCenter, 1.0f };

			float uniformScale = std::max(instanceAttributes.modelTransform.scale.x, std::max(instanceAttributes.modelTransform.scale.y, instanceAttributes.modelTransform.scale.z));

			sphereCenter = instanceAttributes.modelTransform.translation + (instanceAttributes.modelTransform.rotation * (instanceAttributes.modelTransform.scale * sphereCenter));
			sphereRadius *= uniformScale;

			result.max = glm::max(result.max, sphereCenter + glm::vec3{ 1.0f, 1.0f, 1.0f } *sphereRadius);
			result.min = glm::min(result.min, sphereCenter + glm::vec3{ -1.0f, -1.0f, -1.0f } *sphereRadius);
		}

		return result;
	}

	void skin::calculateJointMatrices(const std::vector<glm::mat4>& world, std::vector<glm::mat4>& out, uint32_t writeOffset) const
	{
		for (size_t i = 0; i < skinJoints.size(); i++)
			out[i + writeOffset] = world[skinJoints[i]] * inverseBinds[i];

		return;
	}

	void animation::sample(float t, std::vector<transform>& pose) const
	{
		for (auto& c : channels)
		{
			if (c.timestamps->empty())
				continue;

			float time = t;

			auto it = std::upper_bound(c.timestamps->begin(), c.timestamps->end(), time);

			size_t frame1 = it - c.timestamps->begin();
			size_t frame0 = (frame1 == 0) ? 0 : frame1 - 1;

			if (frame1 >= c.timestamps->size())
				frame1 = c.timestamps->size() - 1;

			float t0 = c.timestamps->operator[](frame0);
			float t1 = c.timestamps->operator[](frame1);

			float alpha = (frame0 == frame1) ? 0.0f : glm::clamp((t - t0) / (t1 - t0), 0.0f, 1.0f);

			if (c.aType == animationType::tr)
			{
				glm::vec3 result = (c.iType == interpolationType::step)
					? c.keyframes->operator[](frame0).translation
					: glm::mix(c.keyframes->operator[](frame0).translation, c.keyframes->operator[](frame1).translation, alpha);


				pose[c.jointIndex].translation = result;
			}
			else if (c.aType == animationType::rt)
			{
				glm::quat result = (c.iType == interpolationType::step)
					? c.keyframes->operator[](frame0).rotation
					: glm::slerp(c.keyframes->operator[](frame0).rotation, c.keyframes->operator[](frame1).rotation, alpha);

				pose[c.jointIndex].rotation = result;
			}
			else if (c.aType == animationType::sc)
			{
				glm::vec3 result = (c.iType == interpolationType::step)
					? c.keyframes->operator[](frame0).scale
					: glm::mix(c.keyframes->operator[](frame0).scale, c.keyframes->operator[](frame1).scale, alpha);

				pose[c.jointIndex].scale = result;
			}
		}
	}
}
