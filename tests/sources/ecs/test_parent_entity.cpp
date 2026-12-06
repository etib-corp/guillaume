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

#include "ecs/test_parent_entity.hpp"

#include <memory>

#include "guillaume/components/bound.hpp"
#include "guillaume/components/hierarchy.hpp"
#include "guillaume/ecs/component_registry.hpp"
#include "guillaume/ecs/entity_filler.hpp"
#include "guillaume/ecs/entity_registry_container.hpp"
#include "guillaume/ecs/parent_entity_filler.hpp"

namespace guillaume::ecs::tests
{
	namespace
	{
		using Parent = ParentEntityFiller<components::Bound>;
		using Child	 = EntityFiller<components::Bound>;

		const components::Hierarchy &
			hierarchyOf(const ComponentRegistry &registry,
						const std::shared_ptr<Entity> &entity)
		{
			return registry.getComponent<components::Hierarchy>(
				entity->getIdentifier());
		}
	}	 // namespace

	TEST_F(TestParentEntity, AddEntitySetsTheHierarchyParentAndLayer)
	{
		ComponentRegistry registry;
		EntityRegistryContainer scene;

		auto parent = std::make_shared<Parent>(registry);
		auto child	= std::make_shared<Child>(registry);

		scene.addEntity(parent);
		parent->addEntity(child);

		EXPECT_EQ(hierarchyOf(registry, child).getParentIdentifier(),
				  parent->getIdentifier());
		EXPECT_EQ(hierarchyOf(registry, child).getLayer(), 1);
		EXPECT_EQ(child->getLayer(), 1);
		EXPECT_TRUE(
			hierarchyOf(registry, parent).hasChild(child->getIdentifier()));

		// The scene owns the parent only; the child belongs to the parent.
		ASSERT_EQ(scene.getEntities().size(), 1U);
		EXPECT_EQ(scene.getEntities().front(), parent);
		EXPECT_EQ(parent->getEntities().size(), 1U);
	}

	TEST_F(TestParentEntity, SetParentTransfersOwnershipFromTheScene)
	{
		ComponentRegistry registry;
		EntityRegistryContainer scene;

		auto parent = std::make_shared<Parent>(registry);
		auto child	= std::make_shared<Child>(registry);

		scene.addEntity(child);
		ASSERT_EQ(scene.getEntities().size(), 1U);

		child->setParent(parent);

		EXPECT_TRUE(scene.getEntities().empty());
		ASSERT_EQ(parent->getEntities().size(), 1U);
		EXPECT_EQ(parent->getEntities().front(), child);
		EXPECT_EQ(hierarchyOf(registry, child).getParentIdentifier(),
				  parent->getIdentifier());
		EXPECT_EQ(child->getParent(), parent);
	}

	TEST_F(TestParentEntity, ReparentingMovesOwnershipAndHierarchy)
	{
		ComponentRegistry registry;

		auto first	= std::make_shared<Parent>(registry);
		auto second = std::make_shared<Parent>(registry);
		auto child	= std::make_shared<Child>(registry);

		first->addEntity(child);
		ASSERT_EQ(first->getEntities().size(), 1U);

		child->setParent(second);

		EXPECT_TRUE(first->getEntities().empty());
		ASSERT_EQ(second->getEntities().size(), 1U);
		EXPECT_EQ(second->getEntities().front(), child);
		EXPECT_FALSE(
			hierarchyOf(registry, first).hasChild(child->getIdentifier()));
		EXPECT_TRUE(
			hierarchyOf(registry, second).hasChild(child->getIdentifier()));
		EXPECT_EQ(hierarchyOf(registry, child).getParentIdentifier(),
				  second->getIdentifier());
	}

	TEST_F(TestParentEntity, RemovingTheParentRemovesTheChildAndClearsTheLink)
	{
		ComponentRegistry registry;
		EntityRegistryContainer scene;

		auto parent				   = std::make_shared<Parent>(registry);
		auto child				   = std::make_shared<Child>(registry);
		const auto childIdentifier = child->getIdentifier();

		scene.addEntity(parent);
		parent->addEntity(child);

		ASSERT_TRUE(scene.removeEntity(parent->getIdentifier()));

		EXPECT_EQ(child->getParent(), nullptr);
		EXPECT_FALSE(
			registry.hasComponent<components::Hierarchy>(childIdentifier));
		EXPECT_FALSE(registry.hasComponent<components::Bound>(childIdentifier));
	}

	TEST_F(TestParentEntity, GetParentIsNullForAChildOnlyOwnedByAddEntity)
	{
		ComponentRegistry registry;

		auto parent = std::make_shared<Parent>(registry);
		auto child	= std::make_shared<Child>(registry);

		parent->addEntity(child);

		EXPECT_EQ(child->getParent(), nullptr);
		EXPECT_EQ(hierarchyOf(registry, child).getParentIdentifier(),
				  parent->getIdentifier());
	}

	TEST_F(TestParentEntity, SetParentNullReleasesOwnershipAndKeepsComponents)
	{
		ComponentRegistry registry;
		EntityRegistryContainer scene;

		auto child = std::make_shared<Child>(registry);
		scene.addEntity(child);
		ASSERT_EQ(scene.getEntities().size(), 1U);

		child->setParent(nullptr);

		EXPECT_TRUE(scene.getEntities().empty());
		EXPECT_FALSE(hierarchyOf(registry, child).hasParent());
		EXPECT_TRUE(
			registry.hasComponent<components::Bound>(child->getIdentifier()));
	}

	TEST_F(TestParentEntity, AddEntityTwiceOwnsTheChildOnce)
	{
		ComponentRegistry registry;

		auto parent = std::make_shared<Parent>(registry);
		auto child	= std::make_shared<Child>(registry);

		parent->addEntity(child);
		parent->addEntity(child);

		EXPECT_EQ(parent->getEntities().size(), 1U);
		EXPECT_EQ(hierarchyOf(registry, parent).getChildIdentifiers().size(),
				  1U);
	}

}	 // namespace guillaume::ecs::tests
