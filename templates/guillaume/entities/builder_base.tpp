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

#include "guillaume/entities/builder_base.hpp"

namespace guillaume::entities
{

	template<typename EntityType>
	EntityBuilderBase<EntityType>::EntityBuilderBase(
		ecs::ComponentRegistry &componentRegistry,
		ecs::EntityRegistry &entityRegistry)
		: ecs::EntityBuilder(componentRegistry, entityRegistry)
	{
	}

	template<typename EntityType>
	std::shared_ptr<EntityType> EntityBuilderBase<EntityType>::registerEntity(
		std::shared_ptr<ecs::Entity> parent)
	{
		auto entity = buildEntity();

		if (entity != nullptr) {
			entity->setSelf(entity);
			entity->setParent(parent);
			// setParent already handed the entity to the parent when the
			// parent is an entity registry; only a non-registry parent, or
			// no parent, leaves the registration to the builder's registry.
			if (dynamic_cast<ecs::EntityRegistry *>(parent.get()) == nullptr) {
				this->getEntityRegistry().addEntity(entity);
			}
		}

		reset();

		return entity;
	}

}	 // namespace guillaume::entities
