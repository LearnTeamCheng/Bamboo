#pragma once
#include "PrimitiveBatch.h"
#include "BatchState.h"
#include "../../Assets/AssetHandle.h"
#include "../../Core/Assert.h"

#include <array>

namespace Bamboo
{
    struct SpriteVertexLayout
    {
        Vector3 position;
        Color color;
        ///@brief 纹理坐标
        Vector2 texCoord;
        float texIndex;
    };

    /// @brief 精灵批次：自己管理本批次的纹理**槽表**，但不持有任何纹理对象。
    ///
    /// 职责边界（这是本类刻意保持很薄的原因）：
    ///  - **槽位分配**（去重 + 编号）在批次里：槽号要写进顶点，而顶点只在当前批次内
    ///    有效；槽表放外层会出现"清表与用表"的时序矛盾，且同一纹理跨批次会拿到不同槽号。
    ///  - **绑定纹理**不在批次里：那需要纹理对象（Ref<Texture2D>），批次不持有它。
    ///    批次只把"用了哪些槽、每个槽是哪个 id"暴露出去，由渲染器去绑。
    ///
    /// 因此它既不依赖资源系统（AssetHandle），也不依赖纹理对象（Ref<Texture2D>），
    /// 顶点里只有一个 float 槽号。
    ///
    /// 关于虚函数：本类**没有任何虚函数**。基类是 CRTP，这里提供同名非虚方法
    /// （Init/BeginBatch/Flush），在自己的实现里显式调用基类版本。调用方持有的是
    /// 具体类型，所以分发依然在编译期完成。
    class SpriteBatch : public PrimitiveBatch<SpriteBatch, SpriteVertexLayout>
    {
    public:
        /// 与 sprite.frag 里 sampler2D textureSampler[32] 的数组长度保持一致
        static constexpr uint32_t kMaxTextureSlots = SpriteSlotTable::kMaxTextureSlots;
        /// 槽 0 保留给白纹理（"没有贴图"）
        static constexpr uint32_t kWhiteSlot = SpriteSlotTable::kWhiteSlot;

        /// 整张图的 UV，顺序与 kBasePositions 一致（左下、右下、右上、左上）
        static constexpr std::array<Vector2, 4> kFullUV = {
            Vector2{0.0f, 0.0f},
            Vector2{1.0f, 0.0f},
            Vector2{1.0f, 1.0f},
            Vector2{0.0f, 1.0f},
        };

        SpriteBatch() : PrimitiveBatch({.vertsPerPrimitive = 4, .indicesPerPrimitive = 6}) {}

        /// 非虚：调用方是具体类型，直接静态调用即可
        void Init(uint32_t maxCount)
        {
            PrimitiveBatch::Init(maxCount);
            ResetSlots();
        }

        void BeginBatch()
        {
            PrimitiveBatch::BeginBatch();
            ResetSlots();
        }

        /// @brief 绘制本批次（不含纹理绑定）。
        ///
        /// **绑定纹理是渲染器的责任**：它持有 id → Ref<Texture2D> 的帧内表。
        /// 渲染器应在调用 Flush 之前，自己遍历 GetSlotTextureId(0..UsedSlotCount()-1)
        /// 把纹理绑到对应槽上 —— 顺序必须是"先绑、后画"。
        void Flush(BatchStatistics &stats)
        {
            PrimitiveBatch::Flush(stats);
        }

        BufferLayout GetVertexLayout() const
        {
            // 属性按**顺序**绑定到 location 0..3（见 OpenGLVertexArray::AddVertexBuffer，
            // 它用递增计数器而不查属性名，所以名字只是注释）。顺序必须与 sprite.vert 的
            // layout(location=N) 对齐：
            //   0 = aPos(Float3), 1 = Color(Float4), 2 = aTexCoord(Float2), 3 = aTexIndex(Float)
            return {
                {ShaderDatatType::Float3, "aPos"},
                {ShaderDatatType::Float4, "Color"},
                {ShaderDatatType::Float2, "aTexCoord"},
                {ShaderDatatType::Float, "aTexIndex"},
            };
        }

        Ref<IndexBuffer> CreateIndexBuffer() const
        {
            const uint32_t n = m_BatchData.maxCount;
            const uint32_t ipp = m_BatchData.indicesPerPrimitive; // 每个图元的索引数（精灵 = 6）

            std::vector<uint32_t> indices(n * ipp);
            uint32_t offset = 0;

            // 注意：i 遍历的是**索引数组的下标**，边界必须是"索引总数 n * ipp"，
            // 不能写成 i < n（n 是图元数），否则循环只跑 1/6 次，其余索引保持为 0。
            for (uint32_t i = 0; i < n * ipp; i += ipp)
            {
                indices[i + 0] = offset + 0;
                indices[i + 1] = offset + 1;
                indices[i + 2] = offset + 2;

                indices[i + 3] = offset + 2;
                indices[i + 4] = offset + 3;
                indices[i + 5] = offset + 0;

                offset += m_BatchData.vertsPerPrimitive;
            }
            return IndexBuffer::Create(indices.data(), (uint32_t)indices.size());
        }

        Ref<Shader> GetShader() const
        {
            return Shader::Create("sprite",
                                  "BambooAssets/Shaders/sprite.vert",
                                  "BambooAssets/Shaders/sprite.frag");
        }

        /// @brief 本批 32 个纹理槽是否已全部占用（白槽 + 31 张有效纹理）
        ///
        /// 注意：槽满本身不一定需要换批。句柄已在本批槽表中时可以复用，无效句柄用白槽；
        /// 提交前请用 NeedsNewBatchFor(handle) 判断。
        bool IsTextureSlotsFull() const { return m_Slots.UsedSlotCount() >= kMaxTextureSlots; }

        /// @brief 当前用了几个槽（1 = 只有槽 0 的白纹理）
        uint32_t UsedSlotCount() const { return m_Slots.UsedSlotCount(); }

        /// @brief 槽号 → 资源句柄（渲染器用它向资源层借纹理来绑定）
        ///
        /// 存句柄而不是"纹理 id"，是因为句柄本来就是渲染层与资源层共享的身份类型
        /// （可序列化、可哈希）。这样全流程只有一种键，不需要再做 id 映射或类型转换。
        const AssetHandle &GetSlotHandle(uint32_t slot) const
        {
            return m_Slots.GetSlotHandle(slot);
        }

        /// @brief 提交前是否需要先 NextBatch：图元容量已满，或需要一个新的纹理槽。
        ///
        /// 已在本批槽表中的句柄复用原槽，无效句柄落白槽；这两种情况不会仅因槽满而换批。
        bool NeedsNewBatchFor(const AssetHandle &handle) const
        {
            return IsFull() || m_Slots.RequiresNewBatch(handle);
        }

        /// @brief 提交一个精灵。
        ///
        /// uv 不传（或传全零）都表示"用整张图" —— 摆场景时只需要给 size，
        /// 不必关心图集坐标；只有真正用图集时才需要填 uv。
        ///
        /// handle 无效表示"没有贴图"，落到槽 0（白纹理）。
        void Submit(const Matrix4 &transform,
                    const Color &color,
                    const std::array<Vector2, 4> &uv = kFullUV,
                    AssetHandle handle = {})
        {
            // 调用方必须在提交前确认 NeedsNewBatchFor(handle) 为 false；这里断言兜底。
            BAMBOO_ASSERT(!IsFull(), "SpriteBatch is full —— Renderer2D 应在提交前换批次");

            uint32_t slot = kWhiteSlot;
            if (!m_Slots.GetOrAllocate(handle, slot))
            {
                BAMBOO_ASSERT(false,
                              "SpriteBatch texture slots are full (32) —— 新纹理应在提交前换批次");
                slot = kWhiteSlot;
            }

            const std::array<Vector2, 4> &coords = IsUvSet(uv) ? uv : kFullUV;

            SpriteVertexLayout *v = AllocVertex();
            for (int i = 0; i < 4; ++i)
            {
                v[i].position = transform * kBasePositions[i];
                v[i].color = color;
                v[i].texCoord = coords[i];
                v[i].texIndex = static_cast<float>(slot);
            }
            Commit();
        }

    private:
        /// @brief uv 是否被显式设置过（全零 = 未设置 → 用整张图）
        static bool IsUvSet(const std::array<Vector2, 4> &uv)
        {
            for (int i = 0; i < 4; ++i)
            {
                if (uv[i].x != 0.0f || uv[i].y != 0.0f)
                    return true;
            }
            return false;
        }

        /// @brief 清空槽表：槽 0 归白纹理（由渲染器绑定时填），其余空出
        void ResetSlots()
        {
            m_Slots.Reset();
        }

        static constexpr Vector3 kBasePositions[] = {
            {-0.5f, -0.5f, 0.0f},
            {0.5f, -0.5f, 0.0f},
            {0.5f, 0.5f, 0.0f},
            {-0.5f, 0.5f, 0.0f}

        };

        /// 槽位表：槽号 → 资源句柄。只在"当前批次"内有效。**不持有纹理对象。**
        SpriteSlotTable m_Slots;
    };
};
