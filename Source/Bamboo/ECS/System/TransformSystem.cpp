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

            // 当前无父子层级，world = local；rotation 仍不参与矩阵（保持既有行为）。
            const Matrix4 local = Matrix4::Translate(transform.position) * Matrix4::Scale(transform.scale);
            transform.ApplyMatrices(local, local);
        }
    }
}
