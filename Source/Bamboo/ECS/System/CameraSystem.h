#pragma once
#include "ISystem.h"

namespace Bamboo
{
    class Camera;
    class World;

    /// @brief 选择主相机：优先 CameraComponent.primary（多个 primary 取最后遍历到的）；
    /// 若没有 primary，则回退到旧规则（最后遍历到的相机）；没有相机返回 nullptr。
    /// RendererSystem 与 Scene::GetMainCamera 共用同一规则。
    Camera *SelectMainCamera(World &world);

    class CameraSystem : public ISystem
    {
    public:
        void Update(SystemContext &context, float deltaTime) override;
        /// Transform 阶段完成后、Renderer 之前更新相机视图。
        SystemPhase GetPhase() const override { return SystemPhase::Render; }
    };
}
