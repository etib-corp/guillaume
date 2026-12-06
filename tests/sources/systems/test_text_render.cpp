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

#include <algorithm>
#include <limits>
#include <memory>

#include <utility/graphic/renderable.hpp>
#include <utility/graphic/text/text.hpp>
#include <utility/system_io/default_system_io.hpp>

#include "guillaume/components/color.hpp"
#include "guillaume/components/text.hpp"
#include "guillaume/components/transform.hpp"
#include "guillaume/ecs/component_registry.hpp"
#include "guillaume/ecs/entity_registry.hpp"
#include "guillaume/ecs/entity_registry_container.hpp"

#include "mocks/engine_mock.hpp"
#include "systems/test_text_render.hpp"

namespace
{
	/**
	 * @brief Read the content of a renderable when it is a text object.
	 * @param object The renderable to inspect.
	 * @return The text content, or an empty string for non-text renderables.
	 */
	std::string renderableText(
		const std::shared_ptr<utility::graphic::Renderable> &object)
	{
		if (const auto text =
				std::dynamic_pointer_cast<utility::graphic::Text>(object)) {
			return text->getContent();
		}
		return {};
	}

	class TextRenderFixture: public guillaume::systems::tests::TestTextRender
	{
		protected:
		std::unique_ptr<guillaume::tests::EngineMock> engineStub =
			std::make_unique<guillaume::tests::EngineMock>();
		guillaume::tests::EngineMock *enginePtr = engineStub.get();
		std::unique_ptr<utility::Engine> engine { std::move(engineStub) };
		utility::DefaultSystemIO systemIo;
		std::shared_ptr<utility::RessourceProvider> ressourceProvider =
			std::make_shared<utility::RessourceProvider>(systemIo);
		guillaume::systems::TextRender textRenderSystem { ressourceProvider,
														  *engine };
		guillaume::ecs::ComponentRegistry componentRegistry;
		guillaume::ecs::EntityRegistryContainer entityRegistry;
		guillaume::ecs::Entity::Identifier entityIdentifier {
			guillaume::ecs::Entity::InvalidIdentifier
		};

		void SetUp(void) override
		{
			auto entity		 = std::make_shared<guillaume::ecs::Entity>();
			entityIdentifier = entity->getIdentifier();
			entity->setSignature(guillaume::ecs::Entity::getSignatureFromTypes<
								 guillaume::components::Transform,
								 guillaume::components::Text,
								 guillaume::components::Color>());
			entityRegistry.addEntity(std::move(entity));

			componentRegistry.addComponent<guillaume::components::Transform>(
				entityIdentifier);
			componentRegistry.addComponent<guillaume::components::Text>(
				entityIdentifier);
			componentRegistry.addComponent<guillaume::components::Color>(
				entityIdentifier);

			componentRegistry
				.getComponent<guillaume::components::Text>(entityIdentifier)
				.setContent("Hello");

			textRenderSystem.bindComponentRegistry(componentRegistry);
		}

		void TearDown(void) override
		{
			textRenderSystem.unbindComponentRegistry();
		}
	};

}	 // namespace

TEST_F(TextRenderFixture, ReusesRenderObjectWhenTextStateIsUnchanged)
{
	textRenderSystem.update(entityIdentifier);
	textRenderSystem.update(entityIdentifier);

	EXPECT_EQ(enginePtr->createObjectCallCount, 1);
	EXPECT_EQ(enginePtr->updateObjectCallCount, 1);
	EXPECT_EQ(enginePtr->removeObjectCallCount, 0);
	EXPECT_EQ(textRenderSystem.size(), 1);
}

TEST_F(TextRenderFixture, UpdatesRenderObjectWhenContentChanges)
{
	textRenderSystem.update(entityIdentifier);

	componentRegistry
		.getComponent<guillaume::components::Text>(entityIdentifier)
		.setContent("New content");

	textRenderSystem.update(entityIdentifier);

	EXPECT_EQ(enginePtr->createObjectCallCount, 1);
	EXPECT_EQ(enginePtr->updateObjectCallCount, 1);
	EXPECT_EQ(enginePtr->removeObjectCallCount, 0);
	EXPECT_EQ(enginePtr->lastUpdatedObject, 1);
	EXPECT_EQ(renderableText(enginePtr->lastUpdate()), "New content");
	EXPECT_EQ(textRenderSystem.size(), 1);
}

TEST_F(TextRenderFixture, UpdatesRenderObjectWhenPoseChanges)
{
	textRenderSystem.update(entityIdentifier);

	componentRegistry
		.getComponent<guillaume::components::Transform>(entityIdentifier)
		.setPose(utility::graphic::PoseF(
			utility::graphic::PositionF(10.0f, 20.0f, 30.0f),
			utility::graphic::OrientationF()));

	textRenderSystem.update(entityIdentifier);

	EXPECT_EQ(enginePtr->createObjectCallCount, 1);
	EXPECT_EQ(enginePtr->updateObjectCallCount, 1);
	EXPECT_EQ(enginePtr->removeObjectCallCount, 0);
	EXPECT_EQ(enginePtr->lastUpdatedObject, 1);
	EXPECT_EQ(textRenderSystem.size(), 1);
}

TEST_F(TextRenderFixture, SkipsUploadWhenNothingChanged)
{
	textRenderSystem.update(entityIdentifier);
	componentRegistry.resetChangedFlags();
	textRenderSystem.update(entityIdentifier);

	EXPECT_EQ(enginePtr->createObjectCallCount, 1);
	EXPECT_EQ(enginePtr->updateObjectCallCount, 0);
	EXPECT_EQ(textRenderSystem.size(), 1);

	// The unchanged update still marks the object used, so a full frame
	// around it keeps the handle.
	textRenderSystem.prepare();
	textRenderSystem.update(entityIdentifier);
	textRenderSystem.cleanup();

	EXPECT_EQ(enginePtr->removeObjectCallCount, 0);
	EXPECT_EQ(textRenderSystem.size(), 1);

	// Changing the text marks the entity changed and the next update
	// uploads the new content.
	componentRegistry
		.getComponent<guillaume::components::Text>(entityIdentifier)
		.setContent("New content");
	textRenderSystem.update(entityIdentifier);

	EXPECT_EQ(enginePtr->updateObjectCallCount, 1);
	EXPECT_EQ(renderableText(enginePtr->lastUpdate()), "New content");
	EXPECT_EQ(textRenderSystem.size(), 1);
}

TEST_F(TextRenderFixture, RemovesRenderObjectWhenNoSceneUsesIt)
{
	// First frame: the active scene renders its text.
	textRenderSystem.prepare();
	textRenderSystem.update(entityIdentifier);
	textRenderSystem.cleanup();

	EXPECT_EQ(enginePtr->createObjectCallCount, 1);
	EXPECT_EQ(enginePtr->removeObjectCallCount, 0);

	// Next frame: another scene is active and this text is not rendered.
	textRenderSystem.prepare();
	textRenderSystem.cleanup();

	EXPECT_EQ(enginePtr->removeObjectCallCount, 1);
	EXPECT_EQ(enginePtr->lastRemovedObject, 1);
	EXPECT_EQ(textRenderSystem.size(), 0);
}

TEST_F(TextRenderFixture, RecreatesRenderObjectAfterCleanup)
{
	// The handle is gone after a frame without the entity, so rendering it
	// again (scene switched back) creates a fresh object.
	textRenderSystem.prepare();
	textRenderSystem.update(entityIdentifier);
	textRenderSystem.cleanup();
	textRenderSystem.prepare();
	textRenderSystem.cleanup();

	textRenderSystem.update(entityIdentifier);

	EXPECT_EQ(enginePtr->createObjectCallCount, 2);
	EXPECT_EQ(enginePtr->removeObjectCallCount, 1);
	EXPECT_EQ(textRenderSystem.size(), 1);
}

TEST_F(TextRenderFixture, AnchorsGlyphBoxTopLeftOnPosition)
{
	const utility::graphic::PositionF anchor(100.0f, 50.0f, 0.0f);
	componentRegistry
		.getComponent<guillaume::components::Transform>(entityIdentifier)
		.setPose(
			utility::graphic::PoseF(anchor, utility::graphic::OrientationF()));

	textRenderSystem.update(entityIdentifier);

	auto renderable = std::dynamic_pointer_cast<utility::graphic::Text>(
		enginePtr->lastCreated());
	ASSERT_NE(renderable, nullptr);

	const auto meshes = renderable->getMeshes();
	ASSERT_FALSE(meshes.empty());
	ASSERT_NE(meshes.front(), nullptr);
	const auto &vertices = meshes.front()->getVertices();
	ASSERT_FALSE(vertices.empty());

	float minX = std::numeric_limits<float>::max();
	float maxY = std::numeric_limits<float>::lowest();
	for (const auto &vertex: vertices) {
		const auto &position = vertex.getPosition();
		minX				 = std::min(minX, position[0]);
		maxY				 = std::max(maxY, position[1]);
	}

	// The model translation must map the local glyph-box top-left onto the
	// entity position (identity orientation in this test).
	const auto &posePosition = renderable->getPose().getPosition();
	EXPECT_NEAR(posePosition[0] + minX, anchor[0], 1e-3f);
	EXPECT_NEAR(posePosition[1] + maxY, anchor[1], 1e-3f);
}

TEST_F(TextRenderFixture, BakesWorldSpaceGlyphsWithIdentityPose)
{
	const utility::graphic::PositionF anchor(100.0f, 50.0f, 0.0f);
	componentRegistry
		.getComponent<guillaume::components::Transform>(entityIdentifier)
		.setPose(
			utility::graphic::PoseF(anchor, utility::graphic::OrientationF()));

	textRenderSystem.update(entityIdentifier);

	auto renderable = std::dynamic_pointer_cast<utility::graphic::Text>(
		enginePtr->lastCreated());
	ASSERT_NE(renderable, nullptr);

	// The pose is reset to identity: the glyphs are already in world space,
	// so the renderable must not rely on the renderer applying a matrix.
	const auto &posePosition = renderable->getPose().getPosition();
	EXPECT_FLOAT_EQ(posePosition[0], 0.0f);
	EXPECT_FLOAT_EQ(posePosition[1], 0.0f);
	EXPECT_FLOAT_EQ(posePosition[2], 0.0f);

	const auto meshes = renderable->getMeshes();
	ASSERT_FALSE(meshes.empty());
	ASSERT_NE(meshes.front(), nullptr);
	const auto &vertices = meshes.front()->getVertices();
	ASSERT_FALSE(vertices.empty());

	float minX = std::numeric_limits<float>::max();
	float maxX = std::numeric_limits<float>::lowest();
	float maxY = std::numeric_limits<float>::lowest();
	for (const auto &vertex: vertices) {
		const auto &position = vertex.getPosition();
		minX				 = std::min(minX, position[0]);
		maxX				 = std::max(maxX, position[0]);
		maxY				 = std::max(maxY, position[1]);
	}

	// Baked into world space: top-left on the entity position, extending right.
	EXPECT_NEAR(minX, anchor[0], 1e-3f);
	EXPECT_NEAR(maxY, anchor[1], 1e-3f);
	EXPECT_GT(maxX, anchor[0]);
}
