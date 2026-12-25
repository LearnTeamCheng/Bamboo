#include "CameraSystem.h"

#include "../Component/CameraComponent.h"
#include "../Component/TransformComponent.h"
#include "../Entity.h"
#include "../SystemContext.h"
#include "../World.h"
#include "../../Graphics/Camera.h"

namespace Bamboo
{
    Camera *SelectMainCamera(World &world)
    {
        auto &registry = world.GetRegistry();
        auto view = registry.view<CameraComponent, TransformComponent>();
        Camera *primary = nullptr;
        Camera *fallback = nullptr;
        for (auto entity : view)
        {
            auto &camera = view.get<CameraComponent>(entity);
            fallback = &camera.currentCamera;
            if (camera.primary)
            {
                primary = &camera.currentCamera;
            }
        }
        return primary != nullptr ? primary : fallback;
    }

    void CameraSystem::Update(SystemContext &context, float)
    {
        auto view = context.world.GetRegistry().view<CameraComponent, TransformComponent>();
        for (auto entity : view)
        {
            auto &camera = view.get<CameraComponent>(entity);
            auto &transform = view.get<TransformComponent>(entity);

            // 所有相机都保持有效 view：View = 相机 Transform world 的完整逆（含 T/Rz/S）。
            camera.currentCamera.SetView(transform.GetWorldMatrix().Inverse());
        }
    }
}
