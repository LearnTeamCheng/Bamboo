#pragma once

#include "./Math/Vector2.h"
#include "./Math/Vector3.h"
#include "./Math/Matrix4.h"
#include "./Math/Color.h"
#include "./Graphics/ITextureSource.h"
#include "./Assets/AssetHandle.h"
#include <array>
#include <cstdint>
#include <functional>

namespace Bamboo
{
    class Camera;

    /// @brief 2D 渲染器：有状态的批处理器 + 绘制入口。
    ///
    /// 关于纹理：它**不持有任何纹理对象**。需要纹理时，把 AssetHandle 交给注入的
    /// ITextureSource（由资源层实现）换回一个**借用**的 Texture*，调 Bind(slot) 后放手。
    /// 渲染器不知道纹理从哪来、也不参与它的生命周期。
    ///
    /// 因此 DrawSprite 收的是 **AssetHandle**（可序列化的资源身份）：
    /// 调用方（收集系统）不需要解析资源，也不需要知道纹理是什么。
    ///
    /// 四边形与精灵共用同一个 SpriteBatch：DrawQuad 以无效句柄 + 全 UV 提交到白色槽 0，
    /// 因此混用时的绘制顺序就是提交顺序，容量与纹理槽也共用同一套上限。
    class Renderer2D
    {
    public:
        /// @param textureSource 纹理视图来源，必须非空；由 Application 在初始化时传入
        ///        AssetManager。白纹理由 ITextureSource/AssetManager 持有并提供。
        static void Init(ITextureSource *textureSource);

        static void BeginScene();
        static void BeginScene(const Camera &camera);
        static void EndScene();
        static void Shutdown();

        static void DrawQuad(const Vector2 &position, const Vector2 &size, const Color &color);
        static void DrawQuad(const Vector3 &position, const Vector2 &size, const Color &color);
        static void DrawQuad(const Matrix4 &localMatrix, const Color &color);

        /// @brief 绘制精灵/贴图四边形。uv 不传表示用整张图（摆场景时只需要给 size）。
        ///
        /// handle 无效（或未加载）时自动回落到白纹理，调用方不需要处理这种情况。
        /// 四边形与精灵共用同一个 100 图元/32 槽的批次，直接交错调用时按提交顺序绘制。
        static void DrawSprite(const Matrix4 &localMatrix, const Color &color, AssetHandle handle);
        static void DrawSprite(const Matrix4 &localMatrix, const Color &color,
                               const std::array<Vector2, 4> &uv, AssetHandle handle);

        static void DrawTriangle(const Vector3 &position, const Color &color);

        struct Statistics
        {
            uint32_t DrawCalls{0};       ///< 本帧实际 DrawIndexed 次数（跨自动 NextBatch 累计）
            uint32_t Batches{0};         ///< 本帧非空批次 flush 次数（当前每次实际 draw 一次）
            uint32_t Sprites{0};         ///< 本帧 DrawSprite 提交数
            uint32_t Quads{0};           ///< 本帧 DrawQuad 提交的纯色四边形数
            uint32_t Triangles{0};       ///< 本帧 DrawTriangle 提交数
            uint32_t TextureBindings{0}; ///< 本帧实际 Texture::Bind 调用次数
        };
        /// @brief 最近一次 BeginScene..EndScene 的累计统计；EndScene 后仍可读。
        static Statistics GetStatistics();

        /// @brief BatchRecord 中纹理槽表的长度，必须与 SpriteBatch::kMaxTextureSlots 一致。
        static constexpr uint32_t RecordedTextureSlotCount = 32;

        /// @brief 无窗口/GL 模式（InitHeadless）下每次非空 Flush 的只读批次快照。
        struct BatchRecord
        {
            uint32_t TriangleCount{0};
            /// 统一 SpriteBatch 中按提交入口区分的逻辑数量（实际共用同一缓冲/一次 draw）
            uint32_t QuadCount{0};
            uint32_t SpriteCount{0};
            /// 统一批次非空时有效：本批已占用的纹理槽数（含槽 0 白纹理）
            uint32_t SpriteSlotCount{0};
            /// 槽号 → 句柄；只有 [0, SpriteSlotCount) 有意义，槽 0 是白纹理（无效句柄）
            std::array<AssetHandle, RecordedTextureSlotCount> SpriteSlotHandles{};
            /// 本批最后一个精灵顶点的 texIndex（槽号）；无精灵时无意义
            float LastSpriteTexIndex{0.0f};
        };
        using BatchObserver = std::function<void(const BatchRecord &)>;

        /// @brief 无窗口/GL 的纯 CPU 初始化：只分配批次 CPU 存储并设置批次状态。
        ///
        /// 之后 Flush 不创建/调用任何 GL 资源，只把每个非空批次的快照交给 observer。
        /// 回归测试用这个模式直接驱动 DrawQuad/DrawSprite/DrawTriangle 公共入口。
        /// 不要在该模式下调用 BeginScene(camera)；结束时配对调用 Shutdown()。
        static void InitHeadless(BatchObserver observer);

    private:
        static void StartBatch();
        static void NextBatch();
        static void Flush();
        static void SubmitQuad(const Matrix4 &localMatrix, const Color &color);
        static void SubmitSprite(const Matrix4 &localMatrix, const Color &color,
                                 const std::array<Vector2, 4> &uv, AssetHandle handle);
    };
};
