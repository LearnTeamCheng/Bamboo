#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "../Bamboo/Core/Ref.h"
#include "Shader.h"

namespace Bamboo
{
    /// @brief 绘制状态的最小抽象。
    ///
    /// 它存在的意义有两个：
    ///  1. **决定能不能合批** —— 批次中断的真正依据是"材质变了"。现在它恰好等价于
    ///     "纹理变了"，将来加上混合模式、shader 变体后，判据应该留在这里而不是散回调用点。
    ///  2. **作为排序次键** —— 主键是 ZOrder（保证层次正确），次键是材质（减少批次中断）。
    ///     没有次键时，两张纹理交替的精灵会让每个精灵各占一个批次，批处理完全白做。
    ///
    /// 注意：textureID 是**纹理的 GPU id（整数）**，不是 AssetHandle ——
    /// 渲染层不直接依赖资源管理器（docs/README.md §3.2 的 2D 渲染路径）。资源解析留在上层。
    class SpriteMaterial
    {
    public:
        /// 纹理的 GPU 句柄（Texture::GetRendererID()）。0 表示"未设置" → 用白纹理。
        uint32_t textureID{0};
        Ref<Shader> shader;

        SpriteMaterial() = default;
        explicit SpriteMaterial(uint32_t textureId) : textureID(textureId) {}

        /// @brief 批次中断的判据：材质不同就必须换批次
        bool operator==(const SpriteMaterial &other) const
        {
            return textureID == other.textureID && SameShader(other);
        }
        bool operator!=(const SpriteMaterial &other) const { return !(*this == other); }

        /// @brief 排序次键：先按 shader、再按纹理，让相同状态的精灵靠在一起
        bool operator<(const SpriteMaterial &other) const
        {
            const uint32_t a = ShaderID();
            const uint32_t b = other.ShaderID();
            if (a != b)
                return a < b;
            return textureID < other.textureID;
        }

        uint32_t ShaderID() const { return shader ? static_cast<uint32_t>(std::hash<std::string>{}(shader->GetName())) : 0u; }

    private:
        bool SameShader(const SpriteMaterial &other) const
        {
            // ⚠️ 这里按 shader 名称比较，属于权宜之计：
            //    Shader 没有 operator==，也没有 GetRendererID()，Ref<Shader> 的默认比较是
            //    "指针相等"——同一个 shader 被 Create 两次会得到两个对象，指针比较会误判为不同。
            //    按名称比较在"同名即同 shader"的前提下是对的（正好也和 Renderer2D 每次
            //    重建 shader 的现状吻合）。
            // 建议后续给 Shader 补一个 GetRendererID()（OpenGL 的 GLuint 程序 id），
            // 那时把这里改成比 id、并把名字比较删掉。
            if (!shader || !other.shader)
                return shader == other.shader; // 都空 / 一空一有
            return shader->GetName() == other.shader->GetName();
        }
    };
};
