#pragma once
#include "PrimitiveBatch.h"
#include "../../Assets/AssetHandle.h"
#include "../Core/Assert.h"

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
        static constexpr uint32_t kMaxTextureSlots = 32;
        /// 槽 0 保留给白纹理（"没有贴图"）
        static constexpr uint32_t kWhiteSlot = 0;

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

        /// @brief 纹理槽是否已满 —— 满了必须换批次，否则会超过 shader 的 sampler 数组长度
        bool IsTextureSlotsFull() const { return m_UsedSlots >= kMaxTextureSlots; }

        /// @brief 当前用了几个槽（1 = 只有槽 0 的白纹理）
        uint32_t UsedSlotCount() const { return m_UsedSlots; }

        /// @brief 槽号 → 资源句柄（渲染器用它向资源层借纹理来绑定）
        ///
        /// 存句柄而不是"纹理 id"，是因为句柄本来就是渲染层与资源层共享的身份类型
        /// （可序列化、可哈希）。这样全流程只有一种键，不需要再做 id 映射或类型转换。
        const AssetHandle &GetSlotHandle(uint32_t slot) const
        {
            static const AssetHandle kInvalid{};
            return slot < m_SlotHandles.size() ? m_SlotHandles[slot] : kInvalid;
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
            // 调用方必须在提交前确认 !IsFull()：这里只能断言，Release 下越界写是未定义行为
            BAMBOO_ASSERT(!IsFull(), "SpriteBatch is full —— Renderer2D 应在提交前换批次");

            uint32_t slot = kWhiteSlot;
            if (handle.IsValid())
            {
                BAMBOO_ASSERT(!IsTextureSlotsFull(),
                              "SpriteBatch texture slots are full (32) —— 应在提交前换批次");
                if (!GetOrAllocateSlot(handle, slot))
                {
                    slot = kWhiteSlot; // 槽满时退回白纹理，避免写出 sampler 数组范围
                }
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
            m_SlotHandles.assign(kMaxTextureSlots, AssetHandle{});
            m_UsedSlots = 1;
        }

        /// @brief 取句柄对应的槽号，没有就分配一个。返回 false 表示槽已满。
        bool GetOrAllocateSlot(const AssetHandle &handle, uint32_t &outSlot)
        {
            // 线性查找：槽最多 32 个，比哈希表更快且无堆分配。
            for (uint32_t slot = kWhiteSlot + 1; slot < m_UsedSlots; ++slot)
            {
                if (m_SlotHandles[slot] == handle)
                {
                    outSlot = slot;
                    return true;
                }
            }

            if (m_UsedSlots >= kMaxTextureSlots)
            {
                return false;
            }

            outSlot = m_UsedSlots++;
            m_SlotHandles[outSlot] = handle;
            return true;
        }

        static constexpr Vector3 kBasePositions[] = {
            {-0.5f, -0.5f, 0.0f},
            {0.5f, -0.5f, 0.0f},
            {0.5f, 0.5f, 0.0f},
            {-0.5f, 0.5f, 0.0f}

        };

        /// 槽位表：槽号 → 资源句柄。只在"当前批次"内有效。**不持有纹理对象。**
        std::vector<AssetHandle> m_SlotHandles;
        uint32_t m_UsedSlots{0};
    };
};
