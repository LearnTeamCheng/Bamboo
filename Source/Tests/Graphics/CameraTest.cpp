#include <gtest/gtest.h>

#include "Core/Log.h"
#include "ECS/Component/CameraComponent.h"
#include "ECS/Component/QuadComponent.h"
#include "ECS/Component/SpriteRendererComponent.h"
#include "ECS/Entity.h"
#include "ECS/System/CameraSystem.h"
#include "ECS/System/TransformSystem.h"
#include "ECS/SystemContext.h"
#include "ECS/SystemRegistry.h"
#include "ECS/World.h"
#include "Graphics/Camera.h"
#include "Math/Matrix4.h"
#include "Math/Vector2.h"
#include "Math/Vector3.h"
#include "Scene/Scene.h"

#include <cmath>
#include <cstdint>

namespace
{
    constexpr float kPi = 3.14159265358979323846f;

    void UpdateTransforms(Bamboo::World &world)
    {
        Bamboo::SystemContext context{world, nullptr};
        Bamboo::TransformSystem system;
        system.Update(context, 1.0f / 60.0f);
    }

    void UpdateCameraViews(Bamboo::World &world)
    {
        Bamboo::SystemContext context{world, nullptr};
        Bamboo::CameraSystem system;
        system.Update(context, 1.0f / 60.0f);
    }

    void ExpectVectorNear(const Bamboo::Vector3 &actual, const Bamboo::Vector3 &expected,
                          float tolerance = 1e-4f)
    {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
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

    bool IsFinite(const Bamboo::Matrix4 &matrix)
    {
        for (int i = 0; i < 16; ++i)
        {
            if (!std::isfinite(matrix.GetData()[i]))
                return false;
        }
        return true;
    }

    void EnsureLoggerOnce()
    {
        static const bool initialized = []()
        {
            if (spdlog::get("BAMBOO") == nullptr)
            {
                Bamboo::Log::Init();
            }
            return true;
        }();
        (void)initialized;
    }
}

TEST(CameraTest, DefaultConstructedCameraIsFiniteAndDeterministic)
{
    const Bamboo::Camera first;
    const Bamboo::Camera second;

    EXPECT_EQ(first.GetViewportWidth(), 1280u);
    EXPECT_EQ(first.GetViewportHeight(), 720u);
    EXPECT_FLOAT_EQ(first.GetOrthographicSize(), 360.0f);
    EXPECT_FLOAT_EQ(first.GetAspectRatio(), 1280.0f / 720.0f);
    EXPECT_TRUE(IsFinite(first.GetProjection()));
    EXPECT_TRUE(IsFinite(first.GetViewProjection()));
    ExpectMatrixNear(first.GetProjection(), second.GetProjection());

    // 默认像素正交相机：x=±640、y=±360 映射到 NDC ±1。
    const Bamboo::Vector3 topRight = first.GetProjection() * Bamboo::Vector3{640.0f, 360.0f, 0.0f};
    EXPECT_NEAR(topRight.x, 1.0f, 1e-5f);
    EXPECT_NEAR(topRight.y, 1.0f, 1e-5f);
}

TEST(CameraTest, OrthographicUsesHalfHeightAndOrderWithViewportDoesNotMatter)
{
    Bamboo::Camera orthoThenViewport;
    orthoThenViewport.SetOrthographic(25.0f, -10.0f, 10.0f);
    orthoThenViewport.SetViewportSize(200, 100);

    Bamboo::Camera viewportThenOrtho;
    viewportThenOrtho.SetViewportSize(200, 100);
    viewportThenOrtho.SetOrthographic(25.0f, -10.0f, 10.0f);

    EXPECT_EQ(orthoThenViewport.GetViewportWidth(), 200u);
    EXPECT_EQ(orthoThenViewport.GetViewportHeight(), 100u);
    EXPECT_FLOAT_EQ(orthoThenViewport.GetAspectRatio(), 2.0f);
    EXPECT_FLOAT_EQ(orthoThenViewport.GetOrthographicSize(), 25.0f);
    ExpectMatrixNear(orthoThenViewport.GetProjection(), viewportThenOrtho.GetProjection());

    // 半高 25 -> 上下边为 ±25；宽高比 2 -> 左右边为 ±50。
    const Bamboo::Vector3 yEdge =
        orthoThenViewport.GetProjection() * Bamboo::Vector3{0.0f, 25.0f, 0.0f};
    const Bamboo::Vector3 xEdge =
        orthoThenViewport.GetProjection() * Bamboo::Vector3{50.0f, 0.0f, 0.0f};
    EXPECT_NEAR(yEdge.y, 1.0f, 1e-5f);
    EXPECT_NEAR(xEdge.x, 1.0f, 1e-5f);
    ExpectVectorNear(orthoThenViewport.ScreenToWorldPosition({0.0f, 0.0f, 0.0f}),
                     {-50.0f, -25.0f, 0.0f});
    ExpectVectorNear(orthoThenViewport.ScreenToWorldPosition({200.0f, 100.0f, 0.0f}),
                     {50.0f, 25.0f, 0.0f});
    ExpectVectorNear(orthoThenViewport.PixelSizeToWorldSize({200.0f, 100.0f}),
                     {100.0f, 50.0f, 1.0f});
}

TEST(CameraTest, InvalidViewportSizeIsIgnoredAndQueriesStayFinite)
{
    Bamboo::Camera camera;
    camera.SetOrthographic(25.0f, -10.0f, 10.0f);
    camera.SetViewportSize(200, 100);
    const Bamboo::Matrix4 before = camera.GetProjection();

    camera.SetViewportSize(0, 100);
    camera.SetViewportSize(200, 0);
    camera.SetViewportSize(0, 0);

    EXPECT_EQ(camera.GetViewportWidth(), 200u);
    EXPECT_EQ(camera.GetViewportHeight(), 100u);
    EXPECT_FLOAT_EQ(camera.GetAspectRatio(), 2.0f);
    EXPECT_FLOAT_EQ(camera.GetOrthographicSize(), 25.0f);
    ExpectMatrixNear(camera.GetProjection(), before);

    const Bamboo::Vector3 position = camera.ScreenToWorldPosition({100.0f, 50.0f, 0.0f});
    const Bamboo::Vector3 size = camera.PixelSizeToWorldSize({200.0f, 100.0f});
    EXPECT_TRUE(std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z));
    EXPECT_TRUE(std::isfinite(size.x) && std::isfinite(size.y) && std::isfinite(size.z));
    ExpectVectorNear(position, {0.0f, 0.0f, 0.0f});
    ExpectVectorNear(size, {100.0f, 50.0f, 1.0f});
}

TEST(CameraTest, TransformSystemComposesTranslateRotateZScale)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    transform.position = {5.0f, -2.0f, 0.0f};
    transform.rotation = {0.0f, 0.0f, kPi * 0.5f};
    transform.scale = {2.0f, 3.0f, 1.0f};
    UpdateTransforms(world);

    // (1,2) -> Scale(2,3) = (2,6) -> RotateZ(+90° CCW) = (-6,2) -> Translate(5,-2) = (-1,0)。
    ExpectVectorNear(transform.GetWorldMatrix() * Bamboo::Vector3{1.0f, 2.0f, 0.0f},
                     {-1.0f, 0.0f, 0.0f});
    ExpectMatrixNear(transform.GetLocalMatrix(), transform.GetWorldMatrix());
    EXPECT_EQ(transform.GetWorldVersion(), 1u);
}

TEST(CameraTest, CameraSystemViewIsInverseOfFullCameraWorldTransform)
{
    Bamboo::World world;
    Bamboo::Entity entity = world.CreateEntity();
    auto &cameraComponent = entity.AddComponent<Bamboo::CameraComponent>();
    auto &transform = entity.AddComponent<Bamboo::TransformComponent>();
    transform.position = {3.0f, 2.0f, 10.0f};
    transform.rotation = {0.0f, 0.0f, kPi * 0.5f};
    transform.scale = {2.0f, 3.0f, 1.0f};
    cameraComponent.currentCamera.SetOrthographic(32.0f, 1.0f, 100.0f);
    cameraComponent.currentCamera.SetViewportSize(64, 64);

    UpdateTransforms(world);
    UpdateCameraViews(world);

    const Bamboo::Matrix4 &cameraWorld = transform.GetWorldMatrix();
    const Bamboo::Matrix4 &view = cameraComponent.currentCamera.GetView();
    // 相机世界位置 (3,2,10) 经 view 必须落到相机空间原点。
    ExpectVectorNear(view * Bamboo::Vector3{3.0f, 2.0f, 10.0f}, {0.0f, 0.0f, 0.0f});
    // 任意相机局部点经 world 再经 view 必须回到原局部点（覆盖 T*Rz*S 的完整逆）。
    const Bamboo::Vector3 localPoint{1.0f, 0.5f, 0.0f};
    const Bamboo::Vector3 worldPoint = cameraWorld * localPoint;
    ExpectVectorNear(view * worldPoint, localPoint);
}

TEST(CameraTest, CameraSystemUpdatesAllCamerasAndRegistryOrdersTransformFirst)
{
    Bamboo::World world;
    Bamboo::Entity primary = world.CreateEntity();
    Bamboo::Entity secondary = world.CreateEntity();
    primary.AddComponent<Bamboo::CameraComponent>().primary = true;
    primary.AddComponent<Bamboo::TransformComponent>().position = {3.0f, 2.0f, 10.0f};
    primary.GetComponent<Bamboo::TransformComponent>().rotation = {0.0f, 0.0f, kPi * 0.5f};
    secondary.AddComponent<Bamboo::CameraComponent>();
    secondary.AddComponent<Bamboo::TransformComponent>().position = {-7.0f, 4.0f, 10.0f};

    // 按 Scene 的注册顺序：TransformSystem 注册在前，CameraSystem 在 Render 阶段。
    Bamboo::SystemRegistry registry;
    registry.Register<Bamboo::TransformSystem>();
    registry.Register<Bamboo::CameraSystem>();
    Bamboo::SystemContext context{world, nullptr};
    registry.Update(context, 1.0f / 60.0f);

    auto &primaryCamera = primary.GetComponent<Bamboo::CameraComponent>();
    auto &secondaryCamera = secondary.GetComponent<Bamboo::CameraComponent>();
    EXPECT_EQ(primary.GetComponent<Bamboo::TransformComponent>().GetWorldVersion(), 1u);
    ExpectVectorNear(primaryCamera.currentCamera.GetView() *
                         Bamboo::Vector3{3.0f, 2.0f, 10.0f},
                     {0.0f, 0.0f, 0.0f});
    ExpectVectorNear(secondaryCamera.currentCamera.GetView() *
                         Bamboo::Vector3{-7.0f, 4.0f, 10.0f},
                     {0.0f, 0.0f, 0.0f});
}

TEST(CameraTest, MainCameraSelectionPrefersPrimaryThenFallsBack)
{
    Bamboo::World world;
    EXPECT_EQ(Bamboo::SelectMainCamera(world), nullptr);

    Bamboo::Entity fallbackEntity = world.CreateEntity();
    fallbackEntity.AddComponent<Bamboo::CameraComponent>();
    fallbackEntity.AddComponent<Bamboo::TransformComponent>();
    EXPECT_EQ(Bamboo::SelectMainCamera(world),
              &fallbackEntity.GetComponent<Bamboo::CameraComponent>().currentCamera);

    Bamboo::Entity primaryEntity = world.CreateEntity();
    primaryEntity.AddComponent<Bamboo::CameraComponent>().primary = true;
    primaryEntity.AddComponent<Bamboo::TransformComponent>();
    // 再添加一个非 primary 作为最后相机；旧 last-camera 规则会选它，primary 规则必须忽略它。
    Bamboo::Entity lastEntity = world.CreateEntity();
    lastEntity.AddComponent<Bamboo::CameraComponent>();
    lastEntity.AddComponent<Bamboo::TransformComponent>();

    Bamboo::Camera *expectedPrimary =
        &primaryEntity.GetComponent<Bamboo::CameraComponent>().currentCamera;
    EXPECT_EQ(Bamboo::SelectMainCamera(world), expectedPrimary);
    EXPECT_EQ(Bamboo::SelectMainCamera(world), expectedPrimary);

    // 多个 primary：仍遵循稳定的“最后遍历到的 primary”规则。
    Bamboo::Entity secondPrimary = world.CreateEntity();
    secondPrimary.AddComponent<Bamboo::CameraComponent>().primary = true;
    secondPrimary.AddComponent<Bamboo::TransformComponent>();
    Bamboo::Camera *expectedLastPrimary = nullptr;
    auto &registry = world.GetRegistry();
    auto view = registry.view<Bamboo::CameraComponent, Bamboo::TransformComponent>();
    for (auto entity : view)
    {
        auto &cameraComponent = view.get<Bamboo::CameraComponent>(entity);
        if (cameraComponent.primary)
            expectedLastPrimary = &cameraComponent.currentCamera;
    }
    ASSERT_NE(expectedLastPrimary, nullptr);
    EXPECT_EQ(Bamboo::SelectMainCamera(world), expectedLastPrimary);
}

TEST(CameraTest, MainCameraSelectionFallbackWithMultipleNonPrimaryCameras)
{
    Bamboo::World world;
    for (int i = 0; i < 3; ++i)
    {
        Bamboo::Entity entity = world.CreateEntity();
        entity.AddComponent<Bamboo::CameraComponent>();
        entity.AddComponent<Bamboo::TransformComponent>();
    }

    // 以实际 view 遍历顺序确定“最后遍历相机”，不假设 entt 按创建顺序遍历。
    Bamboo::Camera *expectedLast = nullptr;
    int cameraCount = 0;
    auto &registry = world.GetRegistry();
    auto view = registry.view<Bamboo::CameraComponent, Bamboo::TransformComponent>();
    for (auto entity : view)
    {
        auto &cameraComponent = view.get<Bamboo::CameraComponent>(entity);
        EXPECT_FALSE(cameraComponent.primary);
        expectedLast = &cameraComponent.currentCamera;
        ++cameraCount;
    }
    ASSERT_EQ(cameraCount, 3);
    ASSERT_NE(expectedLast, nullptr);
    EXPECT_EQ(Bamboo::SelectMainCamera(world), expectedLast);
    EXPECT_EQ(Bamboo::SelectMainCamera(world), expectedLast);
}

TEST(CameraTest, SceneDefaultPixelCameraMatchesPixelBounds)
{
    EnsureLoggerOnce();
    Bamboo::Scene scene;
    Bamboo::Camera *camera = scene.GetMainCamera();
    ASSERT_NE(camera, nullptr);
    EXPECT_EQ(camera->GetViewportWidth(), 1280u);
    EXPECT_EQ(camera->GetViewportHeight(), 720u);
    EXPECT_FLOAT_EQ(camera->GetOrthographicSize(), 360.0f);
    EXPECT_FLOAT_EQ(camera->GetAspectRatio(), 1280.0f / 720.0f);
    EXPECT_TRUE(IsFinite(camera->GetProjection()));

    const Bamboo::Matrix4 projection = camera->GetProjection();
    const Bamboo::Vector3 topRight = projection * Bamboo::Vector3{640.0f, 360.0f, 0.0f};
    const Bamboo::Vector3 bottomLeft = projection * Bamboo::Vector3{-640.0f, -360.0f, 0.0f};
    EXPECT_NEAR(topRight.x, 1.0f, 1e-5f);
    EXPECT_NEAR(topRight.y, 1.0f, 1e-5f);
    EXPECT_NEAR(bottomLeft.x, -1.0f, 1e-5f);
    EXPECT_NEAR(bottomLeft.y, -1.0f, 1e-5f);
}
