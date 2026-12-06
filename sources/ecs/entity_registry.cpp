/*
 Copyright (c) 2026 ETIB Corporation

 Permission is hereby granted, free of charge, to any person obtaining a copy of
 this software and associated documentation files (the "Software"), to deal in
 the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do
 so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#include "guillaume/ecs/entity_registry.hpp"

#include <algorithm>
#include <atomic>

#include "guillaume/ecs/level_order_traveler.hpp"

namespace guillaume::ecs
{

	namespace
	{
		/**
		 * @brief Get the program-wide tree version.
		 *
		 * It is incremented whenever an entity is added to or removed from
		 * any registry. A registry compares it with the version at which it
		 * cached its breadth-first walk to know whether the cache is stale.
		 * One counter serves all registries because a change in a nested
		 * registry must also invalidate the caches of the registries above.
		 * It is atomic because trees owned by different threads share it.
		 * @return Reference to the counter.
		 */
		std::atomic<std::size_t> &getTreeVersion(void)
		{
			static std::atomic<std::size_t> version { 0 };
			return version;
		}
	}	 // namespace

	void EntityRegistry::addEntity(std::shared_ptr<Entity> entity)
	{
		if (!entity) {
			throw std::invalid_argument(
				"EntityRegistry::addEntity: pointer must not be nullptr");
		}
		if (entity->_ownerRegistry == this) {
			return;
		}

		// Apply the parent link first: it validates the tree (an entity
		// cannot be its own parent or go under a descendant) before this
		// registry takes ownership, so a rejected cycle changes nothing.
		const Entity::Identifier ownerIdentifier = getOwnerIdentifier();
		if (ownerIdentifier != Entity::InvalidIdentifier) {
			entity->setParentIdentifier(ownerIdentifier, getOwnerLayer() + 1);
		} else {
			// A container is not an entity: what it owns directly is a
			// root, even when the entity came from a parent widget.
			entity->setParentIdentifier(Entity::InvalidIdentifier, 0);
		}

		if (entity->_ownerRegistry != nullptr) {
			entity->_ownerRegistry->releaseOwnership(*entity);
		}

		entity->_ownerRegistry = this;
		entity->setSelf(entity);
		accessDirectEntities().push_back(entity);
		++getTreeVersion();
	}

	void EntityRegistry::releaseOwnership(Entity &entity)
	{
		auto &entities = accessDirectEntities();
		const auto iterator =
			std::find_if(entities.begin(), entities.end(),
						 [&entity](const std::shared_ptr<Entity> &owned) {
							 return owned.get() == &entity;
						 });
		// Clear the owner before erasing: the erased handle may be the
		// last one, which destroys the entity and the reference we hold.
		if (entity._ownerRegistry == this) {
			entity._ownerRegistry = nullptr;
		}
		if (iterator != entities.end()) {
			entities.erase(iterator);
			++getTreeVersion();
		}
	}

	Entity::Identifier EntityRegistry::getOwnerIdentifier(void) const noexcept
	{
		return Entity::InvalidIdentifier;
	}

	std::int32_t EntityRegistry::getOwnerLayer(void) const noexcept
	{
		return 0;
	}

	bool EntityRegistry::removeOne(Entity::Identifier identifier,
								   std::vector<Entity::Identifier> &orphans)
	{
		if (identifier == Entity::InvalidIdentifier) {
			return false;
		}

		auto &entities = accessDirectEntities();
		const auto iterator =
			std::find_if(entities.begin(), entities.end(),
						 [identifier](const std::shared_ptr<Entity> &entity) {
							 return entity->getIdentifier() == identifier;
						 });
		if (iterator == entities.end()) {
			for (auto &entity: entities) {
				auto *nested = dynamic_cast<EntityRegistry *>(entity.get());
				if (nested != nullptr
					&& nested->removeOne(identifier, orphans)) {
					return true;
				}
			}
			return false;
		}

		// Keep the entity alive until it is fully released.
		const std::shared_ptr<Entity> entity = *iterator;
		if (auto *nested = dynamic_cast<EntityRegistry *>(entity.get())) {
			nested->clearOwned(orphans);
		}
		const auto children = entity->releaseComponents();
		orphans.insert(orphans.end(), children.begin(), children.end());
		if (entity->_ownerRegistry == this) {
			entity->_ownerRegistry = nullptr;
		}
		entities.erase(iterator);
		++getTreeVersion();
		return true;
	}

	void EntityRegistry::clearOwned(std::vector<Entity::Identifier> &orphans)
	{
		auto &entities = accessDirectEntities();

		for (auto &entity: entities) {
			if (auto *nested = dynamic_cast<EntityRegistry *>(entity.get())) {
				nested->clearOwned(orphans);
			}
			const auto children = entity->releaseComponents();
			orphans.insert(orphans.end(), children.begin(), children.end());
			if (entity->_ownerRegistry == this) {
				entity->_ownerRegistry = nullptr;
			}
		}
		entities.clear();
		++getTreeVersion();
	}

	bool EntityRegistry::removeEntity(Entity::Identifier identifier)
	{
		std::vector<Entity::Identifier> orphans;

		if (!removeOne(identifier, orphans)) {
			return false;
		}
		// Entities parented to a removed one go with it, wherever below this
		// registry they are registered. Most were owned and are already gone.
		while (!orphans.empty()) {
			const Entity::Identifier orphan = orphans.back();
			orphans.pop_back();
			removeOne(orphan, orphans);
		}
		return true;
	}

	std::size_t EntityRegistry::currentTreeVersion(void) noexcept
	{
		return getTreeVersion().load(std::memory_order_relaxed);
	}

	void EntityRegistry::clearEntities(void)
	{
		std::vector<Entity::Identifier> orphans;

		clearOwned(orphans);
	}

	std::vector<std::shared_ptr<Entity>>
		EntityRegistry::getEntitiesBreadthFirst(void)
	{
		if (_cachedVersion == getTreeVersion()) {
			return _bfsCache;
		}

		_bfsCache.clear();
		std::queue<EntityRegistry *> registries;

		registries.push(this);
		while (!registries.empty()) {
			EntityRegistry *registry = registries.front();
			registries.pop();

			for (auto &entity: registry->accessDirectEntities()) {
				_bfsCache.push_back(entity);

				auto *childRegistry =
					dynamic_cast<EntityRegistry *>(entity.get());
				if (childRegistry != nullptr) {
					registries.push(childRegistry);
				}
			}
		}

		_cachedVersion = getTreeVersion();
		return _bfsCache;
	}

	std::vector<std::shared_ptr<Entity>>
		EntityRegistry::getEntitiesBreadthFirst(void) const
	{
		if (_cachedVersion == getTreeVersion()) {
			return _bfsCache;
		}

		_bfsCache.clear();
		std::queue<const EntityRegistry *> registries;

		registries.push(this);
		while (!registries.empty()) {
			const EntityRegistry *registry = registries.front();
			registries.pop();

			for (const auto &entity: registry->accessDirectEntities()) {
				_bfsCache.push_back(entity);

				auto *childRegistry =
					dynamic_cast<const EntityRegistry *>(entity.get());
				if (childRegistry != nullptr) {
					registries.push(childRegistry);
				}
			}
		}

		_cachedVersion = getTreeVersion();
		return _bfsCache;
	}

	std::vector<Entity::Identifier> EntityRegistry::getEntityWithSignature(
		Entity::Signature systemSignature) const
	{
		LevelOrderTraveler traveler;
		return getEntityWithSignature(systemSignature, traveler);
	}

	std::vector<Entity::Identifier> EntityRegistry::getEntityWithSignature(
		Entity::Signature systemSignature,
		const EntityTreeTraveler &traveler) const
	{
		std::vector<Entity::Identifier> matchingIdentifiers;
		for (const auto &entity: traveler.travel(*this)) {
			if ((entity->getSignature() & systemSignature) == systemSignature) {
				matchingIdentifiers.push_back(entity->getIdentifier());
			}
		}

		return matchingIdentifiers;
	}

}	 // namespace guillaume::ecs
