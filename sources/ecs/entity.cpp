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

#include "guillaume/ecs/entity.hpp"

#include <atomic>
#include <stdexcept>

#include "guillaume/components/hierarchy.hpp"
#include "guillaume/ecs/component_registry.hpp"
#include "guillaume/ecs/entity_registry.hpp"

namespace guillaume::ecs
{

	namespace
	{
		/**
		 * @brief Write a layer to an entity and its descendants.
		 * @param registry The registry holding the Hierarchy components.
		 * @param identifier The entity at the top of the subtree.
		 * @param layer The layer of that entity.
		 */
		void propagateLayer(ComponentRegistry &registry,
							Entity::Identifier identifier, std::int32_t layer)
		{
			auto &hierarchy =
				registry.getComponent<components::Hierarchy>(identifier);

			hierarchy.setLayer(layer);
			for (const auto child: hierarchy.getChildIdentifiers()) {
				if (registry.hasComponent<components::Hierarchy>(child)) {
					propagateLayer(registry, child, layer + 1);
				}
			}
		}

		/**
		 * @brief Whether an entity is another one or one of its ancestors.
		 * @param registry The registry holding the Hierarchy components.
		 * @param ancestor The candidate ancestor.
		 * @param identifier The entity to walk up from.
		 * @return True when the walk up reaches the candidate.
		 */
		bool isSelfOrAncestor(const ComponentRegistry &registry,
							  Entity::Identifier ancestor,
							  Entity::Identifier identifier)
		{
			while (identifier != Entity::InvalidIdentifier) {
				if (identifier == ancestor) {
					return true;
				}
				if (!registry.hasComponent<components::Hierarchy>(identifier)) {
					return false;
				}
				identifier =
					registry.getComponent<components::Hierarchy>(identifier)
						.getParentIdentifier();
			}
			return false;
		}
	}	 // namespace

	Entity::Identifier Entity::getNextIdentifier(void)
	{
		static std::atomic<Identifier> currentId { InvalidIdentifier };
		return currentId.fetch_add(1, std::memory_order_relaxed) + 1;
	}

	Entity::Entity(void)
		: utility::logging::Loggable<Entity, utility::logging::DefaultLogger>()
		, _identifier(getNextIdentifier())
	{
	}

	Entity::~Entity(void)
	{
		if (_signatureRegistry != nullptr) {
			_signatureRegistry->detachEntity(*this);
		}
	}

	Entity::Identifier Entity::getIdentifier(void) const noexcept
	{
		return _identifier;
	}

	bool Entity::hasSignatureRegistry(void) const noexcept
	{
		return _signatureRegistry != nullptr;
	}

	Entity::Signature Entity::getSignature(void) const noexcept
	{
		return _signature;
	}

	void Entity::setSignature(const Signature &signature)
	{
		_signature = signature;
	}

	void Entity::attachHierarchy(ComponentRegistry &componentRegistry)
	{
		_hierarchyRegistry = &componentRegistry;
		if (!componentRegistry.hasComponent<components::Hierarchy>(
				_identifier)) {
			componentRegistry.addComponent<components::Hierarchy>(_identifier);
		}
	}

	std::int32_t Entity::getLayer(void) const noexcept
	{
		if (_hierarchyRegistry != nullptr
			&& _hierarchyRegistry->hasComponent<components::Hierarchy>(
				_identifier)) {
			const ComponentRegistry &registry = *_hierarchyRegistry;
			return registry.getComponent<components::Hierarchy>(_identifier)
				.getLayer();
		}
		return _layer;
	}

	void Entity::setSelf(const std::shared_ptr<Entity> &self)
	{
		_self = self;
	}

	void Entity::applyHierarchyParent(Identifier parentIdentifier,
									  std::int32_t layer)
	{
		_layer = layer;
		if (_hierarchyRegistry == nullptr) {
			return;
		}

		auto &registry = *_hierarchyRegistry;
		auto &hierarchy =
			registry.getComponent<components::Hierarchy>(_identifier);
		const Identifier previous = hierarchy.getParentIdentifier();
		if (previous != parentIdentifier) {
			if (registry.hasComponent<components::Hierarchy>(previous)) {
				registry.getComponent<components::Hierarchy>(previous)
					.removeChild(_identifier);
			}
			if (registry.hasComponent<components::Hierarchy>(
					parentIdentifier)) {
				registry.getComponent<components::Hierarchy>(parentIdentifier)
					.addChild(_identifier);
			}
			hierarchy.setParentIdentifier(parentIdentifier);
		}
		propagateLayer(registry, _identifier, layer);
	}

	Entity &Entity::setParent(std::shared_ptr<Entity> parent)
	{
		const Identifier parentIdentifier =
			parent != nullptr ? parent->getIdentifier() : InvalidIdentifier;
		const std::int32_t layer =
			parent != nullptr ? parent->getLayer() + 1 : 0;

		setParentIdentifier(parentIdentifier, layer);
		_parent = parent;

		if (parent == nullptr) {
			if (_ownerRegistry != nullptr) {
				_ownerRegistry->releaseOwnership(*this);
			}
		} else if (auto *parentRegistry =
					   dynamic_cast<EntityRegistry *>(parent.get());
				   parentRegistry != nullptr) {
			if (auto self = _self.lock(); self != nullptr) {
				parentRegistry->addEntity(self);
			}
		}
		return *this;
	}

	Entity &Entity::setParentIdentifier(Entity::Identifier parentIdentifier,
										std::int32_t layer)
	{
		if (parentIdentifier == _identifier) {
			throw std::invalid_argument("An entity cannot be its own parent");
		}
		if (_hierarchyRegistry != nullptr) {
			auto &registry = *_hierarchyRegistry;
			if (isSelfOrAncestor(registry, _identifier, parentIdentifier)) {
				throw std::invalid_argument(
					"An entity cannot be parented to one of its descendants");
			}
		}
		applyHierarchyParent(parentIdentifier, layer);
		return *this;
	}

	std::vector<Entity::Identifier> Entity::releaseComponents(void)
	{
		std::vector<Identifier> children;

		_parent.reset();
		if (_hierarchyRegistry == nullptr) {
			return children;
		}

		auto &registry = *_hierarchyRegistry;
		if (registry.hasComponent<components::Hierarchy>(_identifier)) {
			const auto &hierarchy =
				registry.getComponent<components::Hierarchy>(_identifier);
			const Identifier parent = hierarchy.getParentIdentifier();

			children = hierarchy.getChildIdentifiers();
			if (registry.hasComponent<components::Hierarchy>(parent)) {
				registry.getComponent<components::Hierarchy>(parent)
					.removeChild(_identifier);
			}
			// No child may keep pointing at an entity that is gone.
			for (const auto child: children) {
				if (registry.hasComponent<components::Hierarchy>(child)) {
					registry.getComponent<components::Hierarchy>(child)
						.setParentIdentifier(InvalidIdentifier);
				}
			}
		}
		registry.removeEntity(_identifier);
		_hierarchyRegistry = nullptr;
		return children;
	}

	std::shared_ptr<Entity> Entity::getParent(void) const noexcept
	{
		return _parent.lock();
	}
}	 // namespace guillaume::ecs