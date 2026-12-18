#pragma once
#include <array>

#include "../Bamboo/Math/Color.h"
#include "../Bamboo/Math/Vector2.h"
#include "../Bamboo/Graphics/Texture.h"
#include "../Bamboo/Assets/AssetHandle.h"

namespace Bamboo
{

    struct SpriteRendererComponent
    {
        Color color{Color::White};
        AssetHandle handle;
        /// @brief 大小
        Vector2 size{100.0f, 100.0f};
        /// @brief 排序层级
        int zorder{0};
        /// @brief 透明度
        float opacity{1.0f};
        /// @brief 是否可见
        bool visible{true};
        /// @brief 图集 UV（左下、右下、右上、左上）。
        /// 全零 = 未设置 → 渲染时当作整张图使用，所以画普通精灵不必填这里。
        std::array<Vector2, 4> uv{};

        SpriteRendererComponent() = default;
        SpriteRendererComponent(const SpriteRendererComponent &) = default;
        SpriteRendererComponent(const Color &color) : color(color) {}
    };
}
