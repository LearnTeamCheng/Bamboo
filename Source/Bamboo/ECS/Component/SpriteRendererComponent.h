#pragma once
#include <array>

#include "../Bamboo/Math/Color.h"
#include "../Bamboo/Math/Vector2.h"
#include "../Bamboo/Graphics/Texture.h"
#include "../Bamboo/Assets/AssetHandle.h"
#include "TransformComponent.h"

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

        /// @brief 返回缓存的 worldMatrix * Scale(size)；仅 transform world 版本或 size 变化时重算。
        const Matrix4 &GetModelMatrix(const TransformComponent &transform)
        {
            if (!m_ModelCacheValid ||
                m_CachedTransformWorldVersion != transform.GetWorldVersion() ||
                m_CachedSize != size)
            {
                m_ModelMatrix = transform.GetWorldMatrix() *
                                Matrix4::Scale(Vector3{size.x, size.y, 1.0f});
                m_CachedTransformWorldVersion = transform.GetWorldVersion();
                m_CachedSize = size;
                m_ModelCacheValid = true;
                ++m_ModelVersion;
            }
            return m_ModelMatrix;
        }

        /// @brief 模型矩阵缓存重算次数；无变化再取不递增。
        uint64_t GetModelVersion() const { return m_ModelVersion; }

    private:
        Matrix4 m_ModelMatrix;
        Vector2 m_CachedSize{0.0f, 0.0f};
        uint64_t m_CachedTransformWorldVersion{0};
        uint64_t m_ModelVersion{0};
        bool m_ModelCacheValid{false};
    };
}
