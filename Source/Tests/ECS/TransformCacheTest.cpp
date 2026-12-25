#include <gtest/gtest.h>

#include "ECS/Component/QuadComponent.h"
#include "ECS/Component/SpriteRendererComponent.h"
#include "ECS/Component/TransformComponent.h"
#include "ECS/System/TransformSystem.h"
#include "ECS/SystemContext.h"
#include "ECS/World.h"
#include "ECS/Entity.h"
#include "Math/Matrix4.h"
#include "Math/Vector3.h"

namespace
{
    void UpdateTransforms(Bamboo::World &world)
    {
        Bamboo::SystemContext context{world, nullptr};
        Bamboo::TransformSystem system;
        system.Update(context, 1.0f / 60.0f);
    }

    void ExpectMatrixNear(const Bamboo::Matrix4 &actual, const Bamboo::Matrix4 &expected,
                          float tolerance = 1e-5f)
    {
        for (int row = 0; row < 4; ++row)
        {
            for (int col = 0; col < 4; ++col)
            {
                EXPECT_NEAR(actual(row, col), expected(row, col), tolerance)
                    << "cell (" << row << ", " << col << ")";
            }
        }
    }
}

TEST(TransformCacheTest, FirstUpdateBuildsMatricesAndVersions)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    transform.position = {3.0f, 4.0f, 0.0f};
    transform.scale = {2.0f, 3.0f, 1.0f};

    EXPECT_EQ(transform.GetLocalVersion(), 0u);
    EXPECT_EQ(transform.GetWorldVersion(), 0u);
    UpdateTransforms(world);

    const Bamboo::Matrix4 expected =
        Bamboo::Matrix4::Translate(transform.position) * Bamboo::Matrix4::Scale(transform.scale);
    EXPECT_EQ(transform.GetLocalVersion(), 1u);
    EXPECT_EQ(transform.GetWorldVersion(), 1u);
    ExpectMatrixNear(transform.GetLocalMatrix(), expected);
    ExpectMatrixNear(transform.GetWorldMatrix(), expected);
    EXPECT_FLOAT_EQ(transform.GetWorldMatrix()(0, 3), 3.0f);
    EXPECT_FLOAT_EQ(transform.GetWorldMatrix()(1, 3), 4.0f);
    EXPECT_FLOAT_EQ(transform.GetWorldMatrix()(0, 0), 2.0f);
    EXPECT_FLOAT_EQ(transform.GetWorldMatrix()(1, 1), 3.0f);
}

TEST(TransformCacheTest, UnchangedUpdateDoesNotIncrementVersion)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    transform.position = {1.0f, 2.0f, 0.0f};
    UpdateTransforms(world);
    ASSERT_EQ(transform.GetWorldVersion(), 1u);
    const Bamboo::Matrix4 before = transform.GetWorldMatrix();

    UpdateTransforms(world);
    UpdateTransforms(world);

    EXPECT_EQ(transform.GetLocalVersion(), 1u);
    EXPECT_EQ(transform.GetWorldVersion(), 1u);
    ExpectMatrixNear(transform.GetWorldMatrix(), before);
    EXPECT_FALSE(transform.NeedsMatrixUpdate());
}

TEST(TransformCacheTest, DirectPositionScaleAndRotationWritesInvalidateVersion)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    UpdateTransforms(world);
    ASSERT_EQ(transform.GetWorldVersion(), 1u);

    transform.position = {5.0f, -2.0f, 0.0f};
    EXPECT_TRUE(transform.NeedsMatrixUpdate());
    UpdateTransforms(world);
    EXPECT_EQ(transform.GetWorldVersion(), 2u);
    ExpectMatrixNear(transform.GetWorldMatrix(), Bamboo::Matrix4::Translate({5.0f, -2.0f, 0.0f}));

    transform.scale = {2.0f, 3.0f, 1.0f};
    UpdateTransforms(world);
    EXPECT_EQ(transform.GetWorldVersion(), 3u);
    ExpectMatrixNear(transform.GetWorldMatrix(),
                     Bamboo::Matrix4::Translate({5.0f, -2.0f, 0.0f}) *
                         Bamboo::Matrix4::Scale({2.0f, 3.0f, 1.0f}));

    transform.rotation = {0.0f, 0.0f, 1.0f};
    UpdateTransforms(world);
    EXPECT_EQ(transform.GetWorldVersion(), 4u);
    ExpectMatrixNear(transform.GetWorldMatrix(),
                     Bamboo::Matrix4::Translate({5.0f, -2.0f, 0.0f}) *
                         Bamboo::Matrix4::RotateZ(1.0f) *
                         Bamboo::Matrix4::Scale({2.0f, 3.0f, 1.0f}));
}

TEST(TransformCacheTest, RotationXAndYAreDetectedButDoNotEnterMatrix)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    entity.AddComponent<Bamboo::TransformComponent>();
    entity.AddComponent<Bamboo::SpriteRendererComponent>();
    entity.AddComponent<Bamboo::QuadComponent>();
    auto &transform = entity.GetComponent<Bamboo::TransformComponent>();
    auto &sprite = entity.GetComponent<Bamboo::SpriteRendererComponent>();
    auto &quad = entity.GetComponent<Bamboo::QuadComponent>();
    transform.position = {3.0f, 4.0f, 0.0f};
    transform.scale = {2.0f, 2.0f, 1.0f};
    sprite.size = {4.0f, 5.0f};
    quad.size = {6.0f, 7.0f};
    UpdateTransforms(world);
    ASSERT_EQ(transform.GetWorldVersion(), 1u);
    const Bamboo::Matrix4 expectedSprite =
        Bamboo::Matrix4::Translate({3.0f, 4.0f, 0.0f}) *
        Bamboo::Matrix4::Scale({2.0f, 2.0f, 1.0f}) *
        Bamboo::Matrix4::Scale({4.0f, 5.0f, 1.0f});
    const Bamboo::Matrix4 expectedQuad =
        Bamboo::Matrix4::Translate({3.0f, 4.0f, 0.0f}) *
        Bamboo::Matrix4::Scale({2.0f, 2.0f, 1.0f}) *
        Bamboo::Matrix4::Scale({6.0f, 7.0f, 1.0f});
    ExpectMatrixNear(sprite.GetModelMatrix(transform), expectedSprite);
    ExpectMatrixNear(quad.GetModelMatrix(transform), expectedQuad);
    const uint64_t spriteVersion = sprite.GetModelVersion();
    const uint64_t quadVersion = quad.GetModelVersion();
    ASSERT_EQ(spriteVersion, 1u);
    ASSERT_EQ(quadVersion, 1u);

    transform.rotation = {0.5f, -0.25f, 0.0f};
    EXPECT_TRUE(transform.NeedsMatrixUpdate());
    UpdateTransforms(world);
    EXPECT_EQ(transform.GetWorldVersion(), 2u);
    // P0 仅支持 2D Z 旋转：x/y 仅被版本快照检测，不进入矩阵。
    ExpectMatrixNear(transform.GetWorldMatrix(),
                     Bamboo::Matrix4::Translate({3.0f, 4.0f, 0.0f}) *
                         Bamboo::Matrix4::Scale({2.0f, 2.0f, 1.0f}));
    // 模型缓存随 worldVersion 失效并递增版本，但矩阵不含 x/y 旋转。
    ExpectMatrixNear(sprite.GetModelMatrix(transform), expectedSprite);
    ExpectMatrixNear(quad.GetModelMatrix(transform), expectedQuad);
    EXPECT_EQ(sprite.GetModelVersion(), spriteVersion + 1);
    EXPECT_EQ(quad.GetModelVersion(), quadVersion + 1);
}

TEST(TransformCacheTest, SpriteModelCacheInvalidatesOnTransformAndSize)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    auto &sprite = entity.AddComponent<Bamboo::SpriteRendererComponent>();
    transform.position = {2.0f, 3.0f, 0.0f};
    sprite.size = {4.0f, 5.0f};
    UpdateTransforms(world);

    const Bamboo::Matrix4 expected =
        Bamboo::Matrix4::Translate({2.0f, 3.0f, 0.0f}) * Bamboo::Matrix4::Scale({4.0f, 5.0f, 1.0f});
    ExpectMatrixNear(sprite.GetModelMatrix(transform), expected);
    const uint64_t modelVersion = sprite.GetModelVersion();
    EXPECT_EQ(modelVersion, 1u);

    ExpectMatrixNear(sprite.GetModelMatrix(transform), expected);
    EXPECT_EQ(sprite.GetModelVersion(), modelVersion);

    sprite.size = {8.0f, 10.0f};
    const Bamboo::Matrix4 resized =
        Bamboo::Matrix4::Translate({2.0f, 3.0f, 0.0f}) * Bamboo::Matrix4::Scale({8.0f, 10.0f, 1.0f});
    ExpectMatrixNear(sprite.GetModelMatrix(transform), resized);
    EXPECT_EQ(sprite.GetModelVersion(), modelVersion + 1);
    ExpectMatrixNear(sprite.GetModelMatrix(transform), resized);
    EXPECT_EQ(sprite.GetModelVersion(), modelVersion + 1);

    transform.position = {6.0f, 7.0f, 0.0f};
    UpdateTransforms(world);
    const Bamboo::Matrix4 moved =
        Bamboo::Matrix4::Translate({6.0f, 7.0f, 0.0f}) * Bamboo::Matrix4::Scale({8.0f, 10.0f, 1.0f});
    ExpectMatrixNear(sprite.GetModelMatrix(transform), moved);
    EXPECT_EQ(sprite.GetModelVersion(), modelVersion + 2);
    ExpectMatrixNear(sprite.GetModelMatrix(transform), moved);
    EXPECT_EQ(sprite.GetModelVersion(), modelVersion + 2);
}

TEST(TransformCacheTest, QuadModelCacheInvalidatesOnTransformAndSize)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    auto &quad = entity.AddComponent<Bamboo::QuadComponent>();
    transform.position = {1.0f, -1.0f, 0.0f};
    quad.size = {2.0f, 4.0f};
    UpdateTransforms(world);

    const Bamboo::Matrix4 expected =
        Bamboo::Matrix4::Translate({1.0f, -1.0f, 0.0f}) * Bamboo::Matrix4::Scale({2.0f, 4.0f, 1.0f});
    ExpectMatrixNear(quad.GetModelMatrix(transform), expected);
    const uint64_t modelVersion = quad.GetModelVersion();
    EXPECT_EQ(modelVersion, 1u);

    ExpectMatrixNear(quad.GetModelMatrix(transform), expected);
    EXPECT_EQ(quad.GetModelVersion(), modelVersion);

    quad.size = {3.0f, 6.0f};
    const Bamboo::Matrix4 resized =
        Bamboo::Matrix4::Translate({1.0f, -1.0f, 0.0f}) * Bamboo::Matrix4::Scale({3.0f, 6.0f, 1.0f});
    ExpectMatrixNear(quad.GetModelMatrix(transform), resized);
    EXPECT_EQ(quad.GetModelVersion(), modelVersion + 1);

    transform.scale = {2.0f, 2.0f, 1.0f};
    UpdateTransforms(world);
    const Bamboo::Matrix4 scaled =
        Bamboo::Matrix4::Translate({1.0f, -1.0f, 0.0f}) *
        Bamboo::Matrix4::Scale({2.0f, 2.0f, 1.0f}) * Bamboo::Matrix4::Scale({3.0f, 6.0f, 1.0f});
    ExpectMatrixNear(quad.GetModelMatrix(transform), scaled);
    EXPECT_EQ(quad.GetModelVersion(), modelVersion + 2);
}

TEST(TransformCacheTest, RotationInvalidatesSpriteAndQuadModelCaches)
{
    Bamboo::World world;
    Bamboo::Entity spriteEntity = world.CreateEntity();
    Bamboo::Entity quadEntity = world.CreateEntity();
    spriteEntity.AddComponent<Bamboo::TransformComponent>();
    spriteEntity.AddComponent<Bamboo::SpriteRendererComponent>();
    quadEntity.AddComponent<Bamboo::TransformComponent>();
    quadEntity.AddComponent<Bamboo::QuadComponent>();
    auto &spriteTransform = spriteEntity.GetComponent<Bamboo::TransformComponent>();
    auto &sprite = spriteEntity.GetComponent<Bamboo::SpriteRendererComponent>();
    auto &quadTransform = quadEntity.GetComponent<Bamboo::TransformComponent>();
    auto &quad = quadEntity.GetComponent<Bamboo::QuadComponent>();
    sprite.size = {4.0f, 2.0f};
    quad.size = {4.0f, 2.0f};
    UpdateTransforms(world);

    const Bamboo::Matrix4 unrotated = Bamboo::Matrix4::Scale({4.0f, 2.0f, 1.0f});
    ExpectMatrixNear(sprite.GetModelMatrix(spriteTransform), unrotated);
    ExpectMatrixNear(quad.GetModelMatrix(quadTransform), unrotated);
    const uint64_t spriteVersion = sprite.GetModelVersion();
    const uint64_t quadVersion = quad.GetModelVersion();

    constexpr float HalfPi = 1.5707963267948966f;
    spriteTransform.rotation = {0.0f, 0.0f, HalfPi};
    quadTransform.rotation = {0.0f, 0.0f, HalfPi};
    UpdateTransforms(world);

    const Bamboo::Matrix4 rotated = Bamboo::Matrix4::RotateZ(HalfPi) *
                                    Bamboo::Matrix4::Scale({4.0f, 2.0f, 1.0f});
    ExpectMatrixNear(sprite.GetModelMatrix(spriteTransform), rotated);
    ExpectMatrixNear(quad.GetModelMatrix(quadTransform), rotated);
    EXPECT_EQ(sprite.GetModelVersion(), spriteVersion + 1);
    EXPECT_EQ(quad.GetModelVersion(), quadVersion + 1);
    const Bamboo::Vector3 spriteAxis =
        sprite.GetModelMatrix(spriteTransform) * Bamboo::Vector3{1.0f, 0.0f, 0.0f};
    EXPECT_NEAR(spriteAxis.x, 0.0f, 1e-5f);
    EXPECT_NEAR(spriteAxis.y, 4.0f, 1e-5f);
}

TEST(TransformCacheTest, MultipleEntitiesKeepIndependentVersions)
{
    Bamboo::World world;
    Bamboo::Entity first = world.CreateEntity();
    Bamboo::Entity second = world.CreateEntity();
    first.AddComponent<Bamboo::TransformComponent>();
    second.AddComponent<Bamboo::TransformComponent>();
    // 两个实体都添加完成后重新取引用，避免 entt 存储扩容使先前引用失效。
    auto &firstTransform = first.GetComponent<Bamboo::TransformComponent>();
    auto &secondTransform = second.GetComponent<Bamboo::TransformComponent>();
    firstTransform.position = {1.0f, 0.0f, 0.0f};
    secondTransform.position = {0.0f, 2.0f, 0.0f};
    UpdateTransforms(world);
    ASSERT_EQ(firstTransform.GetWorldVersion(), 1u);
    ASSERT_EQ(secondTransform.GetWorldVersion(), 1u);

    firstTransform.position = {3.0f, 0.0f, 0.0f};
    UpdateTransforms(world);
    EXPECT_EQ(firstTransform.GetWorldVersion(), 2u);
    EXPECT_EQ(secondTransform.GetWorldVersion(), 1u);
    ExpectMatrixNear(firstTransform.GetWorldMatrix(),
                     Bamboo::Matrix4::Translate({3.0f, 0.0f, 0.0f}));
    ExpectMatrixNear(secondTransform.GetWorldMatrix(),
                     Bamboo::Matrix4::Translate({0.0f, 2.0f, 0.0f}));

    secondTransform.scale = {2.0f, 2.0f, 1.0f};
    UpdateTransforms(world);
    EXPECT_EQ(firstTransform.GetWorldVersion(), 2u);
    EXPECT_EQ(secondTransform.GetWorldVersion(), 2u);
}

TEST(TransformCacheTest, LogicPhaseWriteThenTransformPhaseIsSeenByModelCache)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    auto &sprite = entity.AddComponent<Bamboo::SpriteRendererComponent>();
    transform.position = {1.0f, 2.0f, 0.0f};
    sprite.size = {10.0f, 20.0f};

    UpdateTransforms(world); // 首帧 Transform 阶段
    ExpectMatrixNear(sprite.GetModelMatrix(transform),
                     Bamboo::Matrix4::Translate({1.0f, 2.0f, 0.0f}) *
                         Bamboo::Matrix4::Scale({10.0f, 20.0f, 1.0f}));
    const uint64_t oldModelVersion = sprite.GetModelVersion();

    // 模拟 BreakoutSystem 在 Logic 阶段直接写 Transform 字段。
    transform.position = {7.0f, 8.0f, 0.0f};
    sprite.size = {30.0f, 40.0f};
    UpdateTransforms(world); // 随后的 Transform 阶段

    const Bamboo::Matrix4 expected =
        Bamboo::Matrix4::Translate({7.0f, 8.0f, 0.0f}) * Bamboo::Matrix4::Scale({30.0f, 40.0f, 1.0f});
    ExpectMatrixNear(sprite.GetModelMatrix(transform), expected);
    EXPECT_EQ(sprite.GetModelVersion(), oldModelVersion + 1);
    UpdateTransforms(world); // 无变更的下一帧不应重建
    EXPECT_EQ(transform.GetWorldVersion(), 2u);
    EXPECT_EQ(sprite.GetModelVersion(), oldModelVersion + 1);
    ExpectMatrixNear(sprite.GetModelMatrix(transform), expected);
}
