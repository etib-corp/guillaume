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

#include <memory>
#include <vector>

#include "guillaume/ecs/entity_registry.hpp"

namespace guillaume::ecs
{

	/**
	 * @brief An entity that owns child entities: both an Entity and an
	 * EntityRegistry.
	 *
	 * Widgets with children (a card, a menu, a view) derive from it through
	 * ParentEntityFiller. The children it owns stay alive as long as it does
	 * and are reached by the systems through it; removing it with
	 * EntityRegistry::removeEntity removes them too.
	 *
	 * Ownership and the parent hierarchy are one tree: ParentEntity tells
	 * addEntity its own identifier and layer, so a child added to it becomes
	 * its components::Hierarchy child at the next layer.
	 *
	 * @code
	 * parent->addEntity(child);	  // ownership, parent link and layer
	 * child->setParent(parent);	  // transfers ownership to the parent
	 * @endcode
	 *
	 * ParentEntityFiller supplies the components and the Hierarchy.
	 * @see ParentEntityFiller
	 * @see EntityRegistry
	 */
	class ParentEntity: public Entity, public EntityRegistry
	{
		private:
		std::vector<std::shared_ptr<Entity>>
			_children;	  ///< Entities owned directly, in insertion order

		protected:
		/**
		 * @brief Give access to the list of entities this entity owns
		 * directly.
		 * @return Mutable reference to the list, in insertion order.
		 */
		std::vector<std::shared_ptr<Entity>> &
			accessDirectEntities(void) override;

		/**
		 * @brief Give read access to the list of entities this entity owns
		 * directly.
		 * @return Const reference to the list, in insertion order.
		 */
		const std::vector<std::shared_ptr<Entity>> &
			accessDirectEntities(void) const override;

		public:
		/**
		 * @brief Get the identifier of this entity as the owner of its
		 * children.
		 *
		 * addEntity uses it as the hierarchy parent of a child.
		 * @return This entity's identifier.
		 */
		Entity::Identifier getOwnerIdentifier(void) const noexcept override;

		/**
		 * @brief Get this entity's layer, the one below which its children
		 * sit.
		 *
		 * addEntity gives a child getOwnerLayer() + 1.
		 * @return This entity's layer.
		 */
		std::int32_t getOwnerLayer(void) const noexcept override;
	};

}	 // namespace guillaume::ecs