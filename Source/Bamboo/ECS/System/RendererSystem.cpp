#include <algorithm>
#include <vector>

#include "RendererSystem.h"

#include "../Bamboo/ECS/Component/Component.h"
#include "../Bamboo/Graphics/Renderer2D.h"
#include "../Bamboo/Graphics/RendererCommand.h"
#include "../Bamboo/ECS/Entity.h"
#include "../Bamboo/Graphics/Camera.h"
#include "../SystemContext.h"
#include "../World.h"

namespace Bamboo
{
    void RendererSystem::Update(SystemContext &context, float)
    {
        RendererCommand::SetClearColor({0.2f, 0.3f, 0.3f, 1.0f});
        RendererCommand::Clear();

        auto &registry = context.world.GetRegistry();

        Camera *mainCamera = nullptr;
        {
            auto view = registry.view<CameraComponent, TransformComponent>();
            for (auto entity : view)
            {
                auto [camera, transform] = view.get<CameraComponent, TransformComponent>(entity);
                mainCamera = &camera.currentCamera;
            }
        }

        if (mainCamera)
        {
            Renderer2D::BeginScene(*mainCamera);
        }
        else
        {
            Renderer2D::BeginScene();
        }

        // 三角形（旧裸数组路径，保持既有几何行为）。
        {
            auto view = registry.view<TriangleComponent, TransformComponent>();
            for (auto entity : view)
            {
                auto [triangle, transform] = view.get<TriangleComponent, TransformComponent>(entity);
                Renderer2D::DrawTriangle(transform.position, triangle.color);
            }
        }

        // 四边形：模型矩阵由组件按 transform 版本 + size 缓存，这里只读提交。
        {
            auto view = registry.view<QuadComponent, TransformComponent>();
            for (auto entity : view)
            {
                auto [quad, transform] = view.get<QuadComponent, TransformComponent>(entity);
                const Matrix4 &model = quad.GetModelMatrix(transform);
                Renderer2D::DrawQuad(model, quad.color);
            }
        }

        // 精灵：保持既有排序规则（仅 zorder 不全相同时排序；同 z 以 handle UUID 为次键），
        // 模型矩阵由组件按 transform world 版本 + size 缓存，提交时只读缓存。
        {
            auto view = registry.view<SpriteRendererComponent, TransformComponent>();

            m_SpriteDrawList.clear();
            if (m_SpriteDrawList.capacity() < view.size())
            {
                m_SpriteDrawList.reserve(view.size());
            }

            bool needsSort = false;
            int firstZOrder = 0;
            bool first = true;

            for (auto entity : view)
            {
                auto &sprite = view.get<SpriteRendererComponent>(entity);
                if (!sprite.visible)
                    continue;

                const int z = sprite.zorder;
                if (first)
                {
                    firstZOrder = z;
                    first = false;
                }
                else if (z != firstZOrder)
                {
                    needsSort = true;
                }

                m_SpriteDrawList.push_back(SpriteDrawItem{
                    entity,
                    z,
                    static_cast<uint64_t>(sprite.handle.GetUUID().Value())});
            }

            if (needsSort && m_SpriteDrawList.size() > 1)
            {
                std::sort(m_SpriteDrawList.begin(), m_SpriteDrawList.end(),
                          [](const SpriteDrawItem &a, const SpriteDrawItem &b)
                          {
                              if (a.zorder != b.zorder)
                                  return a.zorder < b.zorder;
                              return a.materialKey < b.materialKey;
                          });
            }

            for (const auto &item : m_SpriteDrawList)
            {
                auto *sprite = registry.try_get<SpriteRendererComponent>(item.entity);
                auto *transform = registry.try_get<TransformComponent>(item.entity);
                if (!sprite || !transform)
                    continue;

                const Matrix4 &model = sprite->GetModelMatrix(*transform);
                Renderer2D::DrawSprite(model, sprite->color, sprite->uv, sprite->handle);
            }
        }

        Renderer2D::EndScene();
    }
}
