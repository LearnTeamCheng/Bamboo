#pragma once

#include <cstdint>

#include "../../Math/Vector3.h"
#include "../../Math/Matrix4.h"

namespace Bamboo
{
    struct TransformComponent
    {
        /// 直接写入这些字段仍受支持；TransformSystem 通过已应用输入快照检测变化。
        /// 矩阵只采用 2D 的 rotation.z（弧度，CCW 为正）；rotation.x/y 仅参与变化检测。
        Vector3 position{0.0f, 0.0f, 0.0f};
        Vector3 rotation{0.0f, 0.0f, 0.0f};
        Vector3 scale{1.0f, 1.0f, 1.0f};

        Matrix4 localMatrix;
        Matrix4 worldMatrix;

        TransformComponent() = default;
        TransformComponent(const TransformComponent &other) = default;

        uint64_t GetLocalVersion() const { return m_LocalVersion; }
        uint64_t GetWorldVersion() const { return m_WorldVersion; }
        const Matrix4 &GetLocalMatrix() const { return localMatrix; }
        const Matrix4 &GetWorldMatrix() const { return worldMatrix; }

        /// TransformSystem 查询：直接字段写入也能被检测（与上次应用快照比较）。
        bool NeedsMatrixUpdate() const
        {
            return !m_HasAppliedInput ||
                   position != m_AppliedPosition ||
                   rotation != m_AppliedRotation ||
                   scale != m_AppliedScale;
        }

        /// TransformSystem 完成矩阵构建后调用；只在这里记录输入快照并递增版本。
        void ApplyMatrices(const Matrix4 &local, const Matrix4 &world)
        {
            localMatrix = local;
            worldMatrix = world;
            m_AppliedPosition = position;
            m_AppliedRotation = rotation;
            m_AppliedScale = scale;
            m_HasAppliedInput = true;
            ++m_LocalVersion;
            m_WorldVersion = m_LocalVersion;
        }

    private:
        Vector3 m_AppliedPosition{0.0f, 0.0f, 0.0f};
        Vector3 m_AppliedRotation{0.0f, 0.0f, 0.0f};
        Vector3 m_AppliedScale{1.0f, 1.0f, 1.0f};
        bool m_HasAppliedInput{false};
        uint64_t m_LocalVersion{0};
        uint64_t m_WorldVersion{0};
    };
}
