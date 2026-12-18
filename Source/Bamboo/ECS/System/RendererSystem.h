#pragma once
#include "../Bamboo/ECS/System/ISystem.h"

#include "entt.hpp"
#include <cstdint>
#include <vector>

namespace Bamboo
{
    /// @brief 收集系统：把 ECS 数据整理成绘制调用。
    ///
    /// **职责刻意保持单一**：遍历 + 排序 + 提交。它不持有任何资源状态 ——
    /// 纹理解析归属资源层（AssetManager），批次只认数字 id，渲染器按 id 借用。
    /// 收集系统唯一要做的就是"把可序列化的句柄按正确顺序交出去"。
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
