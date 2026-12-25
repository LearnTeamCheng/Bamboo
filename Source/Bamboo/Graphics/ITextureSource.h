#pragma once

#include "../Assets/AssetHandle.h"

namespace Bamboo
{
    class Texture;

    /// @brief 渲染层与资源层之间**唯一**的接口。
    ///
    /// 这样切分之后，三层各自只认识一件事：
    ///   - RendererSystem（收集）：认识 AssetHandle + 变换/颜色/UV，不认识纹理/批次/GPU；
    ///   - Renderer2D（提交）：认识 Texture* 与槽位，不认识 AssetManager；
    ///   - AssetManager（资源）：认识 AssetHandle → Texture*，不认识谁在画。
    ///
    /// 唯一共享的东西是 **AssetHandle**（它本来就是可序列化的资源身份）。
    /// 注意这里**没有**"句柄 → id"和"id → 纹理"两套入口：只有 GetTexture(handle)
    /// 一个入口，所以渲染器不需要 dynamic_cast，也不需要自己维护 id 映射。
    ///
    /// 返回的是**借用**（borrowed）：纹理生命周期归资源层，渲染器只在 Flush 的
    /// 那一瞬间用它绑定。绑定走 Texture::Bind() —— 唯一的绑定位（不要在别处再写
    /// glActiveTexture/glBindTexture，那会绕过后端抽象）。
    class ITextureSource
    {
    public:
        virtual ~ITextureSource() = default;

        /// @brief 按资源句柄取纹理（借用，不要保存）。
        ///
        /// 白纹理归资源层（AssetManager）持有：无效句柄应返回白纹理；有效但未加载/
        /// 类型不符时优先返回白纹理，也允许返回 nullptr。Renderer2D 对 nullptr 会再查询
        /// 无效句柄（白纹理）作为回退；若仍拿不到白纹理则断言失败，不会静默沿用旧绑定。
        virtual Texture *GetTexture(AssetHandle handle) = 0;
    };
}
