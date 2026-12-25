#include "TransformSystem.h"
#include "../Component/TransformComponent.h"
#include "../SystemContext.h"
#include "../World.h"

namespace Bamboo
{
    void TransformSystem::Update(SystemContext &context, float)
    {
        auto view = context.world.GetRegistry().view<TransformComponent>();
        for (auto entity : view)
        {
            auto &transform = view.get<TransformComponent>(entity);
            if (!transform.NeedsMatrixUpdate())
            {
                continue;
            }

            // 当前无父子层级，world = local；P0 只采用 2D Z 旋转（弧度，CCW 为正）。
            // rotation.x/y 仍由 TransformComponent 快照检测，但不进入矩阵。
            const Matrix4 local = Matrix4::Translate(transform.position) *
                                  Matrix4::RotateZ(transform.rotation.z) *
                                  Matrix4::Scale(transform.scale);
            transform.ApplyMatrices(local, local);
        }
    }
}
