#pragma once
#include "../Bamboo/Math/Vector3.h"
#include "../Bamboo/Math/Color.h"

#include "../Bamboo/Math/Vector2.h"
#include "TransformComponent.h"

namespace Bamboo {

    //@brief 四边形组件
    struct QuadComponent
    {
        Color color;
        Vector2 size;
        QuadComponent() =default;
        QuadComponent(const QuadComponent&) = default;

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
