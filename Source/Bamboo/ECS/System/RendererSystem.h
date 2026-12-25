#pragma once
#include "../Bamboo/ECS/System/ISystem.h"

#include "entt.hpp"
#include <cstdint>
#include <vector>

namespace Bamboo
{
    /// @brief 收集系统：遍历 ECS 组件、保持既有排序规则并提交绘制。
    /// 模型矩阵由组件按 Transform 版本缓存；纹理解析归属资源层，渲染器按句柄借用。
    class RendererSystem : public ISystem
    {
    public:
        virtual void Update(SystemContext &context, float deltaTime) override;
        SystemPhase GetPhase() const override { return SystemPhase::Render; }

    private:
        /// @brief 一条待绘制精灵记录。
        ///
        /// 只存**排序键 + 实体 id**，不存组件指针：指针在实体销毁后会悬垂，
        /// 而实体 id 可以用 registry.try_get 安全复检（可在提交时跳过已销毁的）。
        struct SpriteDrawItem
        {
            entt::entity entity;
            int zorder;
            uint64_t materialKey; // 用 AssetHandle 的 uuid 代表材质身份
        };

        /// 复用缓冲：只在容量不足时增长，稳定场景下不再分配（原先每帧新建 vector）。
        std::vector<SpriteDrawItem> m_SpriteDrawList;
    };
}
