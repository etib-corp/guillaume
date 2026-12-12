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
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#include <memory>
#include <string>

#include "guillaume/components/bound.hpp"
#include "guillaume/components/mesh.hpp"
#include "guillaume/components/transform.hpp"
#include "guillaume/ecs/component_registry.hpp"
#include "guillaume/systems/measure_mesh.hpp"

#include "mocks/engine_mock.hpp"
#include "mocks/fake_system_io.hpp"
#include "systems/test_measure_mesh.hpp"

namespace
{
	const std::string MISSING_MODEL_PATH = "models/does_not_exist.obj";

	class MeasureMeshFixture: public guillaume::systems::tests::TestMeasureMesh
	{
		protected:
		guillaume::tests::EngineMock engine;
		guillaume::tests::FakeSystemIO systemIo;
		std::shared_ptr<utility::RessourceProvider> ressourceProvider =
			std::make_shared<utility::RessourceProvider>(systemIo);
		guillaume::systems::MeasureMesh measureMeshSystem { ressourceProvider,
															engine };
		guillaume::ecs::ComponentRegistry componentRegistry;
		guillaume::ecs::Entity::Identifier entityIdentifier { 1 };

		void SetUp(void) override
		{
			componentRegistry.addComponent<guillaume::components::Transform>(
				entityIdentifier);
			componentRegistry.addComponent<guillaume::components::Bound>(
				entityIdentifier);
			componentRegistry.addComponent<guillaume::components::Mesh>(
				entityIdentifier);
			componentRegistry
				.getComponent<guillaume::components::Mesh>(entityIdentifier)
				.setMeshPath(MISSING_MODEL_PATH);

			measureMeshSystem.bindComponentRegistry(componentRegistry);
		}

		void TearDown(void) override
		{
			measureMeshSystem.unbindComponentRegistry();
		}
	};

}	 // namespace

TEST_F(MeasureMeshFixture, LeavesTheBoundAloneWhenTheModelCannotBeLoaded)
{
	auto &bound = componentRegistry.getComponent<guillaume::components::Bound>(
		entityIdentifier);
	bound.setWidth(12.0f).setHeight(34.0f);

	EXPECT_NO_THROW(measureMeshSystem.update(entityIdentifier));

	// The missing model is skipped: the bound keeps the size it had.
	EXPECT_FLOAT_EQ(bound.getWidth(), 12.0f);
	EXPECT_FLOAT_EQ(bound.getHeight(), 34.0f);
}

TEST_F(MeasureMeshFixture, DoesNotCacheAModelThatCannotBeLoaded)
{
	measureMeshSystem.update(entityIdentifier);
	measureMeshSystem.update(entityIdentifier);

	// Every frame retries the load instead of caching a bogus measurement.
	EXPECT_EQ(measureMeshSystem.size(), 0U);
}
