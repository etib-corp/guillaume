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

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <queue>
#include <vector>

#include "guillaume/ecs/entity.hpp"

namespace guillaume::ecs
{
	class EntityTreeTraveler;
	class System;

	/**
	 * @brief Owns entities and gives the systems the list of entities to
	 * visit.
	 *
	 * Two kinds of object are an EntityRegistry: a Scene, which owns its root
	 * entities (through EntityRegistryContainer), and a ParentEntity, which
	 * owns its children. Because an owned entity can itself be a registry,
	 * registries nest and form the **ownership tree** of a scene. Each frame,
	 * System::routine asks a traveler for every entity of that tree, starting
	 * at the scene.
	 *
	 * The ownership tree and the parent hierarchy are the same tree. A
	 * ParentEntity is an entity, so addEntity makes the child its hierarchy
	 * child too; a Scene is not an entity, so the entities it owns directly
	 * are roots:
	 *
	 * @code
	 * // Add a child under a parent widget (a ParentEntity): ownership,
	 * // components::Hierarchy parent and layer follow together.
	 * parent->addEntity(child);
	 *
	 * // Attaching an owned entity to a parent registry transfers ownership.
	 * child->setParent(parent);
	 *
	 * // Remove it later, from any registry above it, with its own children
	 * // and all their components.
	 * scene.getEntityRegistry().removeEntity(child->getIdentifier());
	 * @endcode
	 *
	 * Things to watch out for:
	 * - addEntity sets the hierarchy parent and the layer when this registry
	 *   is an entity (getOwnerIdentifier() is valid). A container such as a
	 *   scene makes what it owns a root: a hierarchy parent is detached and
	 *   the layer reset to 0. Adding an entity already owned here does
	 *   nothing.
	 * - addEntity rejects a link that would make a cycle, just like
	 *   Entity::setParent: an entity cannot own itself or an ancestor.
	 * - getEntities and getEntity look at the entities this registry owns
	 *   directly; getEntitiesBreadthFirst, getEntityWithSignature,
	 *   removeEntity and clearEntities go through the nested registries too.
	 * - Removing entities while iterating over getEntities() invalidates
	 *   the iteration.
	 *
	 * @see Entity::setParent
	 * @see ParentEntity
	 * @see EntityTreeTraveler
	 */
	class EntityRegistry
	{
		// A system pass compares tree versions to notice that an update()
		// added or removed entities.
		friend class System;
		// addEntity records the owner on the entity and uses setSelf and
		// setParentIdentifier; setParent asks the previous owner to release.
		friend class Entity;

		private:
		/**
		 * @brief Result of the last breadth-first walk of this registry and
		 * the registries nested in it.
		 *
		 * Reused as long as no entity was added to or removed from any
		 * registry of the program; rebuilt on the next walk otherwise.
		 */
		mutable std::vector<std::shared_ptr<Entity>> _bfsCache;

		/**
		 * @brief Value of the program-wide tree version when _bfsCache was
		 * computed. The version is incremented by every addition and removal.
		 */
		mutable std::size_t _cachedVersion { 0 };

		/**
		 * @brief Remove one entity, searched in this registry and the nested
		 * ones, together with everything it owns.
		 *
		 * Entities that are only parented to a removed entity (not owned by
		 * it) are not removed here: their identifiers are reported instead.
		 * @param identifier The identifier of the entity to remove.
		 * @param orphans Receives the identifiers of the entities that were
		 * parented to the removed entities. Identifiers are appended; some
		 * may belong to entities already removed.
		 * @return True when the entity was found and removed.
		 */
		bool removeOne(Entity::Identifier identifier,
					   std::vector<Entity::Identifier> &orphans);

		/**
		 * @brief Stop owning an entity without touching its components.
		 *
		 * Erases the entity from the list this registry owns and clears its
		 * owner link. The owner link is cleared before the erase, because
		 * the erased handle may be the last one and destroy the entity; the
		 * hierarchy parent is left as it is, and addEntity or
		 * Entity::setParent sets the new one. Called when an entity moves to
		 * another owner, and by Entity::setParent(nullptr).
		 * @param entity The entity to release.
		 */
		void releaseOwnership(Entity &entity);

		/**
		 * @brief Remove every entity this registry owns, and everything
		 * they own, releasing their components.
		 * @param orphans Receives the identifiers of the entities that were
		 * parented to the removed entities.
		 */
		void clearOwned(std::vector<Entity::Identifier> &orphans);

		/**
		 * @brief Get the program-wide tree version: a counter incremented
		 * each time an entity is added to or removed from any registry.
		 *
		 * Two equal values mean no tree changed in between. The counter is
		 * atomic, so registries owned by different threads can share it.
		 * @return The current value of the counter.
		 */
		static std::size_t currentTreeVersion(void) noexcept;

		protected:
		/**
		 * @brief Give access to the list of entities this registry owns
		 * directly. Implemented by the class that provides the storage.
		 * @return Mutable reference to the list, in insertion order.
		 */
		virtual std::vector<std::shared_ptr<Entity>> &
			accessDirectEntities(void) = 0;

		/**
		 * @brief Give read access to the list of entities this registry owns
		 * directly.
		 * @return Const reference to the list, in insertion order.
		 */
		virtual const std::vector<std::shared_ptr<Entity>> &
			accessDirectEntities(void) const = 0;

		public:
		/**
		 * @brief Create a registry.
		 */
		EntityRegistry(void) = default;

		/**
		 * @brief Virtual destructor.
		 *
		 * The entity objects are released; their components are not deleted
		 * from the ComponentRegistry. Call clearEntities() first for that.
		 */
		virtual ~EntityRegistry(void) = default;

		/**
		 * @brief Make this registry own an entity, so that it stays alive
		 * and systems visit it.
		 *
		 * The entity is appended after the ones already owned. When this
		 * registry is itself an entity (getOwnerIdentifier() is valid), the
		 * child's components::Hierarchy parent becomes that entity and its
		 * layer becomes getOwnerLayer() + 1; the ownership tree and the
		 * parent tree are then one. When this registry is a container
		 * (getOwnerIdentifier() is Entity::InvalidIdentifier), the entity
		 * becomes a root: a hierarchy parent it had is detached and its layer
		 * is reset to 0. When the entity was owned elsewhere, it is released
		 * from its previous owner, without losing its components. Adding an
		 * entity already owned here does nothing.
		 * @param entity The entity to own. Must not be null.
		 * @throws std::invalid_argument When the entity is null, or when the
		 * link would make a cycle (the entity is its own parent or a
		 * descendant of the registry).
		 */
		virtual void addEntity(std::shared_ptr<Entity> entity);

		/**
		 * @brief Get the identifier of the entity this registry belongs to,
		 * when it is one.
		 *
		 * A ParentEntity is an entity and owns its children: it returns its
		 * identifier, so addEntity can make the child its hierarchy child.
		 * A Scene or an EntityRegistryContainer is not an entity and returns
		 * Entity::InvalidIdentifier: the entities it owns directly are
		 * roots.
		 * @return The owner identifier, or Entity::InvalidIdentifier when
		 * this registry is not an entity.
		 */
		virtual Entity::Identifier getOwnerIdentifier(void) const noexcept;

		/**
		 * @brief Get the layer an entity owned by this registry gets below
		 * its own.
		 *
		 * A ParentEntity returns its own layer, so its children are one
		 * layer deeper. A container has no layer and returns 0.
		 * @return The layer of the owning entity, 0 for a container.
		 */
		virtual std::int32_t getOwnerLayer(void) const noexcept;

		/**
		 * @brief Remove an entity, with its children and all their
		 * components.
		 *
		 * The entity is searched in this registry and in the registries
		 * nested in it. Everything the removed entity owns is removed with
		 * it, and so is every entity parented to it (recursively) that can
		 * be found from this registry; one registered out of reach is only
		 * unlinked (its parent identifier becomes
		 * Entity::InvalidIdentifier). Components are deleted and the entity
		 * leaves the child list of its parent's components::Hierarchy. Render
		 * systems drop its graphics on the next frame.
		 *
		 * `std::shared_ptr`s to a removed entity held elsewhere stay valid
		 * as objects, but the entity has no component left and must not be
		 * used.
		 * @param identifier The identifier of the entity to remove.
		 * @return True when the entity was found and removed; false when it
		 * is not below this registry or the identifier is
		 * Entity::InvalidIdentifier.
		 */
		bool removeEntity(Entity::Identifier identifier);

		/**
		 * @brief Remove every entity owned by this registry, with everything
		 * they own and all their components.
		 *
		 * A widget that rebuilds its children calls it before creating the
		 * new ones. Entities parented to a removed entity but owned
		 * elsewhere are unlinked, not removed.
		 */
		void clearEntities(void);

		/**
		 * @brief Get the entities this registry owns directly.
		 * @return Const reference to the list, in insertion order; the
		 * entities owned by nested registries are not included.
		 */
		const std::vector<std::shared_ptr<Entity>> &getEntities(void) const
		{
			return accessDirectEntities();
		}

		/**
		 * @brief List every entity of this registry and of the registries
		 * nested in it, level by level.
		 *
		 * The entities owned directly come first, in insertion order, then
		 * the entities owned by those, and so on: an owner always comes
		 * before what it owns. The result is cached until an entity is added
		 * or removed anywhere.
		 * @return A copy of the list; empty when the registry owns nothing.
		 */
		std::vector<std::shared_ptr<Entity>> getEntitiesBreadthFirst(void);

		/**
		 * @brief List every entity of this registry and of the registries
		 * nested in it, level by level (const overload).
		 * @return A copy of the list, in the same order as the non-const
		 * overload; empty when the registry owns nothing.
		 */
		std::vector<std::shared_ptr<Entity>>
			getEntitiesBreadthFirst(void) const;

		/**
		 * @brief Find an entity owned directly by this registry, by
		 * identifier.
		 *
		 * Nested registries are not searched.
		 * @tparam EntityType The type the entity is expected to have, for
		 * instance `entities::Button`, or `ecs::Entity` to accept any.
		 * @param identifier The identifier of the entity to find.
		 * @return The entity, or nullptr when this registry does not own an
		 * entity with that identifier or when the entity is not an
		 * `EntityType`.
		 */
		template<InheritFromEntity EntityType>
		std::shared_ptr<EntityType> getEntity(Entity::Identifier identifier)
		{
			if (identifier == Entity::InvalidIdentifier) {
				return nullptr;
			}
			for (auto &entity: accessDirectEntities()) {
				if (entity->getIdentifier() == identifier) {
					return std::dynamic_pointer_cast<EntityType>(entity);
				}
			}
			return nullptr;
		}

		/**
		 * @brief Find an entity owned directly by this registry, by
		 * identifier (const overload).
		 *
		 * Nested registries are not searched.
		 * @tparam EntityType The type the entity is expected to have.
		 * @param identifier The identifier of the entity to find.
		 * @return The entity, or nullptr when this registry does not own an
		 * entity with that identifier or when the entity is not an
		 * `EntityType`.
		 */
		template<InheritFromEntity EntityType> std::shared_ptr<const EntityType>
			getEntity(Entity::Identifier identifier) const
		{
			if (identifier == Entity::InvalidIdentifier) {
				return nullptr;
			}
			for (const auto &entity: accessDirectEntities()) {
				if (entity->getIdentifier() == identifier) {
					return std::dynamic_pointer_cast<const EntityType>(entity);
				}
			}
			return nullptr;
		}

		/**
		 * @brief List the entities that have every component type of a
		 * signature, from the root down.
		 *
		 * Same as the other overload with a LevelOrderTraveler.
		 * @param systemSignature The component types an entity must declare
		 * to be listed. An empty signature matches every entity.
		 * @return The identifiers of the matching entities of this registry
		 * and the nested ones, owners before what they own; empty when none
		 * matches.
		 */
		std::vector<Entity::Identifier>
			getEntityWithSignature(Entity::Signature systemSignature) const;

		/**
		 * @brief List the entities that have every component type of a
		 * signature, in the order chosen by a traveler.
		 *
		 * An entity matches when its own signature (Entity::getSignature)
		 * contains every bit of `systemSignature`; extra bits do not matter.
		 * This is the test System::routine applies.
		 * @param systemSignature The component types an entity must declare
		 * to be listed.
		 * @param traveler Decides the order in which the tree is walked.
		 * @return The identifiers of the matching entities, in traveler
		 * order; empty when none matches.
		 */
		std::vector<Entity::Identifier>
			getEntityWithSignature(Entity::Signature systemSignature,
								   const EntityTreeTraveler &traveler) const;
	};
}	 // namespace guillaume::ecs
