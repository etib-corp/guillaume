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

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <utility/logging/loggable.hpp>
#include <utility/logging/default_logger.hpp>

#include "guillaume/ecs/component.hpp"
#include "guillaume/ecs/component_type_id.hpp"

namespace guillaume::ecs
{
	class ComponentRegistry;
	class EntityRegistry;

	/**
	 * @brief One thing in the UI: an identifier, a signature and a place in
	 * the tree. It holds no state of its own.
	 *
	 * - The **identifier** is the key under which the entity's components
	 *   are stored in a ComponentRegistry. It is unique in the program and
	 *   never reused.
	 * - The **signature** is a bitmask with one bit per component type the
	 *   entity declares. A system visits an entity when the signature
	 *   contains every bit of the system's own signature.
	 * - The **place in the tree** is the parent given to setParent. It is
	 *   mirrored into the entity's components::Hierarchy (parent identifier,
	 *   child identifiers, layer), which is what systems read to walk the
	 *   tree from identifiers alone.
	 *
	 * Widgets (entities::Button, ...) derive from EntityFiller or
	 * ParentEntityFiller, which create the components, set the signature and
	 * attach the Hierarchy. A bare Entity has none of that.
	 *
	 * The ownership tree and the parent hierarchy are the same tree. A parent
	 * widget that owns a child is also its hierarchy parent:
	 * @code
	 * parent->addEntity(child);	// ownership and Hierarchy parent together
	 * child->setParent(parent);	// transfers ownership to the parent
	 * @endcode
	 * setParent keeps only a weak reference to the parent, but hands the
	 * child to the parent registry when the entity has a self reference
	 * (EntityRegistry::addEntity sets one, and so do the builders). A child
	 * therefore stays alive as long as its parent does. A scene or another
	 * EntityRegistryContainer is not an entity: it owns its roots without
	 * making them children of anything.
	 *
	 * @note Entities are handled through `std::shared_ptr`.
	 * @see EntityFiller
	 * @see ComponentRegistry
	 * @see EntityRegistry
	 */
	class Entity:
		protected utility::logging::Loggable<Entity,
											 utility::logging::DefaultLogger>
	{
		public:
		/**
		 * @brief The key under which an entity's components are stored.
		 * Systems and components refer to entities by this value.
		 */
		using Identifier = std::size_t;
		/**
		 * @brief A set of component types, one bit per type (bit position
		 * given by ComponentTypeId, MaxComponentTypes bits).
		 */
		using Signature = std::bitset<128>;

		constexpr static Identifier InvalidIdentifier =
			0;	  ///< "No entity": never the identifier of a real entity

		private:
		friend class ComponentRegistry;
		friend class EntityRegistry;

		/**
		 * @brief Hand out the identifier of a new entity.
		 * @return A value never returned before, starting at 1. Safe to call
		 * from several threads.
		 */
		static Identifier getNextIdentifier(void);

		public:
		/**
		 * @brief Build the signature that has exactly the bits of the given
		 * component types.
		 *
		 * The registry a signature is maintained by does this for every
		 * component it adds or removes. Build a signature this way only for
		 * custom bits, or for an entity that is not attached to a registry:
		 * @code
		 * entity->setSignature(entity->getSignature()
		 * 	| Entity::getSignatureFromTypes<components::Focus>());
		 * @endcode
		 * @tparam ComponentTypes The component types to include.
		 * @return The signature; empty when no type is given.
		 * @throws ComponentTypeLimitExceededException When more than
		 * MaxComponentTypes component types are in use.
		 */
		template<InheritFromComponent... ComponentTypes>
		static Signature getSignatureFromTypes(void);

		private:
		const Identifier _identifier;	 ///< Unique identifier, set once
		Signature _signature;	 ///< Component types the entity declares
		ComponentRegistry *_signatureRegistry {
			nullptr
		};	  ///< Registry keeping the signature in sync; nullptr if none
		std::int32_t _layer {
			0
		};	  ///< Depth in the tree, used when there is no Hierarchy
		std::weak_ptr<Entity> _parent;	  ///< Parent entity; expired if none
		ComponentRegistry *_hierarchyRegistry {
			nullptr
		};	  ///< Registry holding this entity's Hierarchy; nullptr if none
		EntityRegistry *_ownerRegistry {
			nullptr
		};	  ///< Registry that owns this entity; nullptr if none
		std::weak_ptr<Entity> _self;	///< Weak reference to this entity

		/**
		 * @brief Mirror a parent link into components::Hierarchy and the
		 * layer, without a parent `shared_ptr`.
		 *
		 * Updates the child lists of the previous and of the new parent,
		 * the parent identifier and the layers of the entity and of its
		 * descendants.
		 * @param parentIdentifier The parent identifier, or
		 * Entity::InvalidIdentifier to detach the entity.
		 * @param layer The new layer of the entity.
		 */
		void applyHierarchyParent(Entity::Identifier parentIdentifier,
								  std::int32_t layer);

		protected:
		/**
		 * @brief Give the entity a components::Hierarchy in a registry.
		 *
		 * The component is added through ComponentRegistry::addComponent, so
		 * its bit joins the signature when the entity is attached to that
		 * registry. From then on setParent mirrors the parent, the children
		 * and the layer into that component, and getLayer reads it. An
		 * existing Hierarchy of the entity is kept. Called by EntityFiller
		 * and ParentEntityFiller.
		 * @param componentRegistry The registry that stores the component.
		 * The entity keeps a pointer to it, so it must stay alive as long as
		 * the entity is used.
		 */
		void attachHierarchy(ComponentRegistry &componentRegistry);

		/**
		 * @brief Tell whether a registry still maintains the signature.
		 *
		 * A ComponentRegistry clears the link when it is destroyed, so this
		 * also tells whether that registry is still alive. EntityFiller and
		 * ParentEntityFiller check it before detaching themselves.
		 * @return True when the entity is attached to a live registry.
		 */
		bool hasSignatureRegistry(void) const noexcept;

		/**
		 * @brief Replace the signature by the one made of the given
		 * component types.
		 *
		 * Bits set before the call are lost, including the one of
		 * components::Hierarchy.
		 * @tparam ComponentTypes The component types the entity declares.
		 */
		template<InheritFromComponent... ComponentTypes>
		void setSignature(void);

		public:
		/**
		 * @brief Create an entity with a fresh identifier, an empty
		 * signature, no parent and no component.
		 */
		Entity(void);

		/**
		 * @brief Destroy the entity object.
		 *
		 * Detaches it from the registry that maintained its signature, if
		 * any. Its components stay in the registry. Remove an entity with
		 * EntityRegistry::removeEntity to delete them too.
		 */
		virtual ~Entity(void);

		/**
		 * @brief Get the identifier of the entity.
		 * @return The identifier, never InvalidIdentifier.
		 */
		Entity::Identifier getIdentifier(void) const noexcept;

		/**
		 * @brief Get the set of component types the entity declares.
		 * @return A copy of the signature.
		 */
		Entity::Signature getSignature(void) const noexcept;

		/**
		 * @brief Replace the signature of the entity.
		 *
		 * A ComponentRegistry keeps the signature of an entity attached to it
		 * up to date: adding or removing a component sets or clears its bit,
		 * and removing the entity clears the whole signature. Set a signature
		 * by hand only for custom bits, or for an entity that is not attached
		 * to a registry.
		 * @param signature The new signature. Start from getSignature() to
		 * keep the bits already set.
		 */
		void setSignature(const Signature &signature);

		/**
		 * @brief Get the depth of the entity in the tree.
		 *
		 * Read from the entity's components::Hierarchy when it has one.
		 * systems::Layout uses the layer to offset an entity along the
		 * forward axis of its parent, so a child sits in front of it.
		 * @return 0 for an entity without parent, the parent's layer plus one
		 * otherwise.
		 */
		std::int32_t getLayer(void) const noexcept;

		/**
		 * @brief Give the entity a weak reference to itself.
		 *
		 * setParent needs it to hand the entity to the parent registry: it
		 * cannot build a `std::shared_ptr` from `this`. EntityRegistry::
		 * addEntity sets it, and so do the builders before they attach a
		 * widget to its parent.
		 * @param self The shared pointer that owns this entity. It must
		 * point to this entity.
		 */
		void setSelf(const std::shared_ptr<Entity> &self);

		/**
		 * @brief Attach the entity under another one, or detach it.
		 *
		 * The layer becomes the parent's layer plus one (0 when detached).
		 * When the entity has a components::Hierarchy, the tree is mirrored
		 * into the components: the entity leaves the child list of its
		 * previous parent, joins the one of the new parent, stores the
		 * parent's identifier, and the layer of every descendant is
		 * recomputed. Those writes mark the Hierarchy components changed
		 * when a value differs.
		 *
		 * The parent takes ownership when it is an EntityRegistry and the
		 * entity has a self reference (setSelf): the entity leaves its
		 * previous owner without losing its components and is added to the
		 * parent. The ownership tree and the parent links are therefore the
		 * same tree. Without a self reference the entity is only parented;
		 * EntityRegistry::addEntity later gives it one.
		 *
		 * A null parent detaches the entity from the hierarchy and releases
		 * its current ownership, without removing its components.
		 * @param parent The new parent, or nullptr to make the entity a
		 * root. Only a weak reference is kept.
		 * @return Reference to this entity, for chaining.
		 * @throws std::invalid_argument When the parent is the entity itself
		 * or, for an entity with a Hierarchy, one of its descendants. The
		 * tree is left as it was.
		 */
		Entity &setParent(std::shared_ptr<Entity> parent);

		/**
		 * @brief Set the hierarchy parent and layer from identifiers.
		 *
		 * Mirrors the parent link into components::Hierarchy and the layer,
		 * exactly as setParent does, but without a parent `shared_ptr` and
		 * without touching ownership. EntityRegistry::addEntity uses it when
		 * the owning registry is itself an entity, so that ownership and the
		 * hierarchy stay one tree. Like setParent, it rejects a link that
		 * would make a cycle: an entity cannot be its own parent or go under
		 * one of its descendants.
		 * @param parentIdentifier The parent identifier, or
		 * Entity::InvalidIdentifier to detach the entity.
		 * @param layer The new layer of the entity.
		 * @return Reference to this entity, for chaining.
		 * @throws std::invalid_argument When the parent is the entity itself
		 * or one of its descendants. The tree is left as it was.
		 */
		Entity &setParentIdentifier(Entity::Identifier parentIdentifier,
									std::int32_t layer);

		/**
		 * @brief Drop the entity's place in the tree and all its components.
		 *
		 * Removes the entity from its parent's components::Hierarchy, resets
		 * the parent identifier of the entities parented to it to
		 * InvalidIdentifier, and deletes every component stored for it in
		 * the registry given to attachHierarchy. Called by
		 * EntityRegistry::removeEntity; the entity must not be used
		 * afterwards. An entity without Hierarchy only forgets its parent.
		 * @return The identifiers of the entities that were parented to it;
		 * empty when it had no child or no Hierarchy.
		 */
		std::vector<Identifier> releaseComponents(void);

		/**
		 * @brief Get the parent entity, when one was given to setParent.
		 *
		 * An entity owned by a parent widget through EntityRegistry::
		 * addEntity has a hierarchy parent but no `shared_ptr` parent: this
		 * returns nullptr for it. Read the tree from components::Hierarchy
		 * in that case, or keep the parent pointer when it is available.
		 * @return The parent, or nullptr when the entity has none, when it
		 * was only owned through addEntity, or when the parent object was
		 * destroyed.
		 */
		std::shared_ptr<Entity> getParent(void) const noexcept;
	};

	/**
	 * @brief Constrains a template parameter to a type derived from Entity
	 * (or Entity itself).
	 * @tparam Type The type to check.
	 */
	template<typename Type>
	concept InheritFromEntity = std::is_base_of_v<Entity, Type>;

}	 // namespace guillaume::ecs

// Include the implementation of the Entity template methods
#include "guillaume/ecs/entity.tpp"