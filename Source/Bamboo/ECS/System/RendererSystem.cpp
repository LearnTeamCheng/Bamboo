#include <vector>
#include <memory>

#include "RendererSystem.h"

#include "../Bamboo/ECS/Component/Component.h"
#include "../Bamboo/Graphics/Renderer2D.h"
#include "../Bamboo/Graphics/RendererCommand.h"

#include "../Bamboo/ECS/Entity.h"

#include "../Bamboo/Graphics/Camera.h"

#include "../Bamboo/Core/Log.h"
#include "../SystemContext.h"
#include "../World.h"

namespace Bamboo
{
    void RendererSystem::Update(SystemContext &context, float deltaTime)
    {
        // TODO(渲染): 清屏色硬编码在这里，应该来自场景/相机的渲染设置，见 P2-4。
        RendererCommand::SetClearColor({0.2f, 0.3f, 0.3f, 1.0f});
        RendererCommand::Clear();

        auto &registry = context.world.GetRegistry(); // 获取 ECS 注册表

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

        // triangel
        {
            auto view = registry.view<TriangleComponent, TransformComponent>();
            for (auto entity : view)
            {
                auto [triangle, transform] = view.get<TriangleComponent, TransformComponent>(entity);
                // auto model = transform.worldMatrix * Matrix4::Scale(Vector3::One);
                Renderer2D::DrawTriangle(transform.position, triangle.color);
            }
        }

        // quad
        {
            auto view = registry.view<QuadComponent, TransformComponent>();
            for (auto entity : view)
            {
                auto [quad, transform] = view.get<QuadComponent, TransformComponent>(entity);
                auto model = transform.worldMatrix *Matrix4::Scale(quad.size);
                // Renderer2D::DrawQuad(transform.position, Vector2(100, 100), quad.color);
                Renderer2D::DrawQuad(model,quad.color); // 100, 100 是 quad 的大小，而不是 sprite 的大小
            }
        }

        // sprite
        {
            auto view = registry.view<SpriteRendererComponent, TransformComponent>();

            // 排序键 = (ZOrder, 材质)：ZOrder 保证层次正确，材质作为**次键**让同一张
            // 纹理的精灵彼此相邻，从而尽量并进同一个批次。只用 ZOrder 时，两张纹理
            // 交替出现的精灵会让每个精灵各占一个批次，批处理完全白做。
            //
            // 开销控制（避免每帧无谓的排序）：
            //  1) 复用成员缓冲 m_SpriteDrawList —— 一旦长到 N 就不再重新分配；
            //  2) 只有"排序键真的需要区分"时才调用 sort。
            //     常见场景（同一个 zorder 层里的普通 2D 精灵）走的是插入顺序，
            //     省掉 O(n log n)；需要层次时（多 zorder）才排。
            m_SpriteDrawList.clear();
            if (m_SpriteDrawList.capacity() < view.size())
            {
                // 只增不减：下帧同样规模时不再分配
                m_SpriteDrawList.reserve(view.size());
            }

            bool needsSort = false;
            int firstZOrder = 0;
            bool first = true;

            for (auto entity : view)
            {
                auto &sprite = view.get<SpriteRendererComponent>(entity);
                if (!sprite.visible)
                    continue; // 不可见的不进列表，排序和绘制都省掉

                const int z = sprite.zorder;
                if (first)
                {
                    firstZOrder = z;
                    first = false;
                }
                else if (z != firstZOrder)
                {
                    needsSort = true; // 出现不同层级 → 顺序有意义
                }

                m_SpriteDrawList.push_back(SpriteDrawItem{
                    entity,
                    z,
                    static_cast<uint64_t>(sprite.handle.GetUUID().Value())});
            }

            // 同 zorder 时按材质排一次也能减少批次中断，所以这里只在
            // "多个层级"或"同一层级里多种材质"时排。后者无法在同一次遍历里判定，
            // 因此用 needsSort（层级差异）作为主判据：绝大多数 2D 场景的层次需求
            // 就体现在 zorder 上。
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

            // 提交：收集系统**不做任何资源解析**，只把可序列化的句柄交给渲染器。
            // 纹理的解析与缓存归属资源层（AssetManager），批次只认数字 id。
            for (const auto &item : m_SpriteDrawList)
            {
                auto *sprite = registry.try_get<SpriteRendererComponent>(item.entity);
                auto *transform = registry.try_get<TransformComponent>(item.entity);
                if (!sprite || !transform)
                    continue; // 本帧内被销毁的实体，跳过

                // TODO(性能): 精灵的缩放每帧在这里现算；应在 TransformSystem 里
                // 直接产出最终世界矩阵，见 P2-4。
                auto model = transform->worldMatrix * Matrix4::Scale(sprite->size);

                Renderer2D::DrawSprite(model, sprite->color, sprite->uv, sprite->handle);
            }
        }
        Renderer2D::EndScene();
    }
}