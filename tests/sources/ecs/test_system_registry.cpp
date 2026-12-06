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

#include "ecs/test_system_registry.hpp"

#include <memory>
#include <vector>

#include "guillaume/ecs/component_registry.hpp"
#include "guillaume/ecs/entity_registry_container.hpp"
#include "guillaume/ecs/level_order_traveler.hpp"

namespace guillaume::ecs::tests
{

	namespace
	{
		/**
		 * @brief System that records its tag each time it is prepared, so
		 * the test sees which instances ran and in which order.
		 */
		class RecordingSystem: public System
		{
			public:
			RecordingSystem(int tag, std::vector<int> &visits)
				: System(Phase::Layout)
				, _tag(tag)
				, _visits(&visits)
			{
			}

			void update(const ecs::Entity::Identifier &) override
			{
			}

			void prepare(void) override
			{
				_visits->push_back(_tag);
			}

			int getTag(void) const
			{
				return _tag;
			}

			private:
			int _tag;					  ///< Value recorded on each pass
			std::vector<int> *_visits;	  ///< Order of the passes, shared
										  ///< by both instances
		};
	}	 // namespace

	TEST_F(TestSystemRegistry, RegisterNullThrow)
	{
		SystemRegistry systems;
		EXPECT_THROW(systems.registerNewSystem(nullptr), std::invalid_argument);
	}

	TEST_F(TestSystemRegistry, RegisteringSameTypeTwiceKeepsBothInOrder)
	{
		SystemRegistry systems;
		std::vector<int> visits;

		systems.registerNewSystem(std::make_unique<RecordingSystem>(1, visits));
		systems.registerNewSystem(std::make_unique<RecordingSystem>(2, visits));

		const auto &layoutSystems = systems.getSystemsByPhase(Phase::Layout);
		ASSERT_EQ(layoutSystems.size(), 2U);

		auto *first	 = dynamic_cast<RecordingSystem *>(layoutSystems[0].get());
		auto *second = dynamic_cast<RecordingSystem *>(layoutSystems[1].get());
		ASSERT_NE(first, nullptr);
		ASSERT_NE(second, nullptr);
		EXPECT_NE(first, second);
		EXPECT_EQ(first->getTag(), 1);
		EXPECT_EQ(second->getTag(), 2);

		ComponentRegistry components;
		EntityRegistryContainer entities;
		LevelOrderTraveler traveler;

		for (const auto &system: layoutSystems) {
			system->routine(components, entities, traveler);
		}

		ASSERT_EQ(visits.size(), 2U);
		EXPECT_EQ(visits[0], 1);
		EXPECT_EQ(visits[1], 2);
	}
}	 // namespace guillaume::ecs::tests